//
// Printer object for the Printer Application Framework
//
// Copyright © 2019-2025 by Michael R Sweet.
//
// Licensed under Apache License v2.0.  See the file "LICENSE" for more
// information.
//

#include "pappl-private.h"


//
// Local functions...
//

static int	compare_printers(pappl_printer_t *a, pappl_printer_t *b);


//
// '_papplSystemAddPrinter()' - Add a printer to the system object, creating the printers array as needed.
//

void
_papplSystemAddPrinter(
    pappl_system_t  *system,		// I - System
    pappl_printer_t *printer,		// I - Printer
    int             printer_id)		// I - Printer ID or `0` for new
{
  // Add the printer to the system...
  if (printer_id)
  {
    printer->printer_id = printer_id;
  }
  else
  {
    _papplRWLockWrite(system);
    printer->printer_id = system->next_printer_id ++;
    _papplRWUnlock(system);
  }

  _papplRWLockWriteN(system, printers_rwlock);

  if (!system->printers)
    system->printers = cupsArrayNew((cups_array_cb_t)compare_printers, /*cb_data*/NULL, /*hash_cb*/NULL, /*hash_size*/0, /*copy_cb*/NULL, /*free_cb*/NULL);

  cupsArrayAdd(system->printers, printer);

  _papplRWUnlockN(system, printers_rwlock);

  _papplRWLockWrite(system);

  if (!system->default_printer_id)
    system->default_printer_id = printer->printer_id;

  _papplRWUnlock(system);

  _papplSystemConfigChanged(system);
  papplSystemAddEvent(system, printer, NULL, PAPPL_EVENT_PRINTER_CREATED, NULL);
  papplSystemAddEvent(system, printer, NULL, PAPPL_EVENT_SYSTEM_CONFIG_CHANGED, NULL);
}


//
// 'papplSystemCreatePrinters()' - Create newly discovered printers.
//
// This function lists all devices specified by "types" and attempts to add any
// new printers that are found.  The callback function "cb" is invoked for each
// printer that is added.
//

bool					// O - `true` if printers were added, `false` otherwise
papplSystemCreatePrinters(
    pappl_system_t       *system,	// I - System
    pappl_devtype_t      types,		// I - Device types
    pappl_pr_create_cb_t cb,		// I - Callback function
    void                 *cb_data)	// I - Callback data
{
  bool			ret = false;	// Return value
  cups_array_t		*devices;	// Device array
  _pappl_dinfo_t	*d;		// Current device information


  // List the devices...
  devices = _papplDeviceInfoCreateArray();

  papplDeviceList(types, (pappl_device_cb_t)_papplDeviceInfoCallback, devices, papplLogDevice, system);

  // Loop through the devices to find new stuff...
  for (d = (_pappl_dinfo_t *)cupsArrayGetFirst(devices); d; d = (_pappl_dinfo_t *)cupsArrayGetNext(devices))
  {
    pappl_printer_t	*printer = NULL;// New printer

    // See if there is already a printer for this device URI...
    if (papplSystemFindPrinter(system, NULL, 0, d->device_uri))
      continue;			// Printer with this device URI exists

    // Then try creating the printer...
    if ((printer = papplPrinterCreate(system, 0, d->device_info, "auto", d->device_id, d->device_uri)) == NULL)
      continue;			// Printer with this name exists

    // Register the DNS-SD service...
    _papplRWLockRead(printer->system);
      _papplRWLockRead(printer);
	_papplPrinterRegisterDNSSDNoLock(printer);
      _papplRWUnlock(printer);
    _papplRWUnlock(printer->system);

    // Created, return true and invoke the callback if provided...
    ret = true;

    if (cb)
      (cb)(printer, cb_data);
  }

  cupsArrayDelete(devices);

  return (ret);
}


//
// 'papplSystemFindInfraPrinter()' - Find the infrastructure printer associated with an output device.
//

pappl_printer_t *			// O - Priner or `NULL` if none
papplSystemFindInfraPrinter(
    pappl_system_t *system,		// I - System
    const char     *device_uuid)	// I - Device UUID
{
  size_t		i, j,		// Looping vars
			dcount,		// Output device count
			pcount;		// Printer count
  pappl_printer_t	*printer = NULL;// Matching printer
  _pappl_odevice_t	*od;		// Current output device


  // Range check input...
  if (!system || !device_uuid || strncmp(device_uuid, "urn:uuid:", 9))
    return (NULL);

  cupsRWLockRead(&system->printers_rwlock);

  // Loop through the printers to find the one we want...
  //
  // Note: Cannot use cupsArrayGetFirst/Last since other threads might be
  // enumerating the printers array.

  for (i = 0, pcount = cupsArrayGetCount(system->printers); i < pcount; i ++)
  {
    printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

    if (printer->output_devices && !strcmp(printer->name, device_uuid + 9))
      break;

    cupsRWLockRead(&printer->output_rwlock);

    for (j = 0, dcount = cupsArrayGetCount(printer->output_devices); j < dcount; j ++)
    {
      od = (_pappl_odevice_t *)cupsArrayGetElement(printer->output_devices, j);

      if (!strcmp(device_uuid, od->device_uuid))
        break;
    }

    cupsRWUnlock(&printer->output_rwlock);

    if (j < dcount)
      break;
  }

  if (i >= pcount)
    printer = NULL;

  cupsRWUnlock(&system->printers_rwlock);

  return (printer);
}


//
// 'papplSystemFindPrinter()' - Find a printer by resource, ID, or device URI.
//
// This function finds a printer contained in the system using its resource
// path, unique integer identifier, or device URI.  If none of these is
// specified, the current default printer is returned.
//

pappl_printer_t *			// O - Printer or `NULL` if none
papplSystemFindPrinter(
    pappl_system_t *system,		// I - System
    const char     *resource,		// I - Resource path or `NULL`
    int            printer_id,		// I - Printer ID or `0`
    const char     *device_uri)		// I - Device URI or `NULL`
{
  size_t		i,		// Current printer index
			count;		// Printer count
  pappl_printer_t	*printer = NULL;// Matching printer


  // Range check input...
  if (!system)
    return (NULL);

  _papplRWLockRead(system);

  if (resource && (!strcmp(resource, "/") || !strcmp(resource, "/ipp/print") || (!strncmp(resource, "/ipp/print/", 11) && isdigit(resource[11] & 255))))
  {
    printer_id = system->default_printer_id;
    resource   = NULL;
  }

  // Loop through the printers to find the one we want...
  //
  // Note: Cannot use cupsArrayGetFirst/Last since other threads might be
  // enumerating the printers array.

  cupsRWLockRead(&system->printers_rwlock);

  for (i = 0, count = cupsArrayGetCount(system->printers); i < count; i ++)
  {
    printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

    if (resource && !strncasecmp(printer->resource, resource, printer->resourcelen) && (!resource[printer->resourcelen] || resource[printer->resourcelen] == '/'))
      break;
    else if (printer->printer_id == printer_id)
      break;
    else if (device_uri && !strcmp(printer->device_uri, device_uri))
      break;
  }

  cupsRWUnlock(&system->printers_rwlock);

  if (i >= count)
    printer = NULL;

  _papplRWUnlock(system);

  return (printer);
}


//
// 'compare_printers()' - Compare two printers.
//

static int				// O - Result of comparison
compare_printers(pappl_printer_t *a,	// I - First printer
                 pappl_printer_t *b)	// I - Second printer
{
  return (strcmp(a->name, b->name));
}

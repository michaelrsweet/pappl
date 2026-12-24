//
// System object for the Printer Application Framework
//
// Copyright © 2019-2026 by Michael R Sweet.
// Copyright © 2010-2019 by Apple Inc.
//
// Licensed under Apache License v2.0.  See the file "LICENSE" for more
// information.
//

#include "pappl-private.h"
#include "resource-private.h"
#include "device-private.h"


//
// Local globals...
//

static bool	restart_logging = false;// Restart logging?


//
// Local functions...
//

static void	log_dns_sd_error(pappl_system_t *system, const char *message);
static void	make_attributes(pappl_system_t *system);
static void	sighup_handler(int sig);


//
// '_papplSystemAddPrinterIcons()' - (Re)add printer icon resources.
//

void
_papplSystemAddPrinterIcons(
    pappl_system_t  *system,		// I - System
    pappl_printer_t *printer)		// I - Printer
{
  char		path[256];		// Resource path
  pappl_icon_t	*icons = printer->driver_data.icons;
					// Printer icons


  snprintf(path, sizeof(path), "%s/icon-sm.png", printer->uriname);
  papplSystemRemoveResource(system, path);
  if (icons[0].filename[0])
    papplSystemAddResourceFile(system, path, "image/png", icons[0].filename);
  else if (icons[0].data && icons[0].datalen)
    papplSystemAddResourceData(system, path, "image/png", icons[0].data, icons[0].datalen);
  else
    papplSystemAddResourceData(system, path, "image/png", icon_sm_png, sizeof(icon_sm_png));

  snprintf(path, sizeof(path), "%s/icon-md.png", printer->uriname);
  papplSystemRemoveResource(system, path);
  if (icons[1].filename[0])
    papplSystemAddResourceFile(system, path, "image/png", icons[1].filename);
  else if (icons[1].data && icons[1].datalen)
    papplSystemAddResourceData(system, path, "image/png", icons[1].data, icons[1].datalen);
  else
    papplSystemAddResourceData(system, path, "image/png", icon_md_png, sizeof(icon_md_png));

  snprintf(path, sizeof(path), "%s/icon-lg.png", printer->uriname);
  papplSystemRemoveResource(system, path);
  if (icons[2].filename[0])
    papplSystemAddResourceFile(system, path, "image/png", icons[2].filename);
  else if (icons[2].data && icons[2].datalen)
    papplSystemAddResourceData(system, path, "image/png", icons[2].data, icons[2].datalen);
  else
    papplSystemAddResourceData(system, path, "image/png", icon_lg_png, sizeof(icon_lg_png));
}


//
// '_papplSystemCheckAccess()' - Check whether a client connection is allowed.
//
// The "hostname" buffer contains the numeric address on input and is updated
// with the host name when lookups are enabled for network clients.
//

bool					// O - `true` to allow, `false` to deny
_papplSystemCheckAccess(
    pappl_system_t    *system,		// I - System
    const http_addr_t *addr,		// I - Client address
    char              *hostname,	// IO - Client host name
    size_t            hostsize)		// I - Size of host name buffer
{
#if _WIN32
  if (system->access_lookups != PAPPL_HLOOKUP_OFF)
#else
  if (system->access_lookups != PAPPL_HLOOKUP_OFF && addr->addr.sa_family != AF_LOCAL)
#endif // _WIN32
  {
    httpAddrLookup(addr, hostname, (cups_len_t)hostsize);

    if (system->access_lookups == PAPPL_HLOOKUP_DOUBLE)
    {
      // Only use the host name if it resolves back to the client address...
      http_addrlist_t	*addrlist,	// Addresses for host name
			*current;	// Current address

      addrlist = httpAddrGetList(hostname, AF_UNSPEC, NULL);

      for (current = addrlist; current; current = current->next)
      {
        if (httpAddrIsEqual(addr, &current->addr))
          break;
      }

      httpAddrFreeList(addrlist);

      if (!current)
        httpAddrGetString(addr, hostname, hostsize);
    }
  }

  if (system->access_cb)
    return ((system->access_cb)(system, addr, hostname, system->access_cbdata));
  else
    return (true);
}


//
// '_papplSystemConfigChanged()' - Mark the system configuration as changed.
//

void
_papplSystemConfigChanged(
    pappl_system_t *system)		// I - System
{
  _papplMutexLock(system, config_mutex);

  if (system->is_running)
  {
    system->config_time = time(NULL);
    system->config_changes ++;
  }

  _papplMutexUnlock(system, config_mutex);
}


//
// 'papplSystemCreate()' - Create a system object.
//
// This function creates a new system object, which is responsible for managing
// all the printers, jobs, and resources used by the printer application.
//
// The "options" argument specifies which options are enabled for the server:
//
// - `PAPPL_SOPTIONS_NONE`: No options.
// - `PAPPL_SOPTIONS_DNSSD_HOST`: When resolving DNS-SD service name collisions,
//   use the DNS-SD hostname instead of a serial number or UUID.
// - `PAPPL_SOPTIONS_WEB_LOG`: Include the log file web page.
// - `PAPPL_SOPTIONS_MULTI_QUEUE`: Support multiple printers.
// - `PAPPL_SOPTIONS_WEB_NETWORK`: Include the network settings web page.
// - `PAPPL_SOPTIONS_RAW_SOCKET`: Accept jobs via raw sockets starting on port
//   9100 (all but Windows).
// - `PAPPL_SOPTIONS_WEB_REMOTE`: Allow remote queue management.
// - `PAPPL_SOPTIONS_WEB_SECURITY`: Include the security settings web page.
// - `PAPPL_SOPTIONS_WEB_INTERFACE`: Include the standard printer and job monitoring
//   web pages.
// - `PAPPL_SOPTIONS_WEB_TLS`: Include the TLS settings page.
// - `PAPPL_SOPTIONS_USB_PRINTER`: Accept jobs via USB for the default printer
//   (embedded Linux only).
//
// The "name" argument specifies a human-readable name for the system.
//
// The "port" argument specifies the port number to bind to.  A value of `0`
// will cause an available port number to be assigned when the first listener
// is added with the @link papplSystemAddListeners@ function.
//
// The "subtypes" argument specifies one or more comma-delimited DNS-SD service
// sub-types such as "_print" and "_universal".
//
// The "spooldir" argument specifies the location of job files.  If `NULL`, a
// temporary directory is created.
//
// The "logfile" argument specifies where to send log messages.  Three special
// values are recognized:
//
// - `NULL`: log messages are written to a temporary file.
// - "-": log messages are written to the standard error file.
// - "syslog": log messages are sent to the system logging daemon.
//
// The "loglevel" argument specifies the initial logging level.
//
// The "auth_service" argument specifies a PAM authentication service name.  If
// `NULL`, no user authentication will be provided.
//
// The "tls_only" argument controls whether the printer application will accept
// unencrypted connections.  In general, this argument should always be `false`
// (allow unencrypted connections) since not all clients support encrypted
// printing.
//

pappl_system_t *			// O - System object
papplSystemCreate(
    pappl_soptions_t options,		// I - Server options
    const char       *name,		// I - System name
    int              port,		// I - Port number or `0` for auto
    const char       *subtypes,		// I - DNS-SD sub-types or `NULL` for none
    const char       *spooldir,		// I - Spool directory or `NULL` for default
    const char       *logfile,		// I - Log file or `NULL` for default
    pappl_loglevel_t loglevel,		// I - Log level
    const char       *auth_service,	// I - PAM authentication service or `NULL` for none
    bool             tls_only)		// I - Only support TLS connections?
{
  pappl_system_t	*system;	// System object
  const char		*tmpdir = papplGetTempDir();
					// Temporary directory


  if (!name)
    return (NULL);

  // Allocate memory...
  if ((system = (pappl_system_t *)calloc(1, sizeof(pappl_system_t))) == NULL)
    return (NULL);

  // Initialize values...
#if _WIN32
  options &= (pappl_soptions_t)~PAPPL_SOPTIONS_RAW_SOCKET;
#endif // _WIN32

  system->options           = options;
  system->start_time        = time(NULL);
  system->name              = strdup(name);
  system->dns_sd_name       = strdup(name);
  system->port              = port;
  system->directory         = spooldir ? strdup(spooldir) : NULL;
  system->log_fd            = -1;
  system->log_file          = logfile ? strdup(logfile) : NULL;
  system->log_level         = loglevel;
  system->log_max_size      = 1024 * 1024;
  system->next_client       = 1;
  system->next_printer_id   = 1;
  system->subtypes          = subtypes ? strdup(subtypes) : NULL;
  system->tls_only          = tls_only;
  system->admin_gid         = (gid_t)-1;
  system->auth_service      = auth_service ? strdup(auth_service) : NULL;
  system->max_subscriptions = 100;
  system->ext_next_number   = 1;

  _papplRWInit(system);
  _papplMutexInit(system, config_mutex);
  _papplMutexInit(system, log_mutex);
  _papplMutexInit(system, session_mutex);
  _papplMutexInit(system, clients_mutex);
  _papplRWInitN(system, printers_rwlock);
  _papplMutexInit(system, subscription_mutex);
  cupsCondInit(&system->subscription_cond);
  _papplRWInitN(system, timers_rwlock);
  _papplMutexInit(system, ext_mutex);

  papplSystemSetMaxClients(system, 0);
  papplSystemSetMaxImageSize(system, 0, 0, 0);

  if (!system->name || !system->dns_sd_name || (spooldir && !system->directory) || (logfile && !system->log_file) || (subtypes && !system->subtypes) || (auth_service && !system->auth_service))
    goto fatal;

  // Make sure the system name and UUID are initialized...
  papplSystemSetHostName(system, NULL);
  papplSystemSetUUID(system, NULL);

  // See if the spool directory can be created...
  if (!system->directory)
  {
    char	newspooldir[256];	// Spool directory

    snprintf(newspooldir, sizeof(newspooldir), "%s/pappl%d.d", tmpdir, (int)getpid());
    if ((system->directory = strdup(newspooldir)) == NULL)
      goto fatal;
  }

  if (mkdir(system->directory, 0700) && errno != EEXIST)
  {
    perror(system->directory);
    goto fatal;
  }

  // Initialize logging...
  if (system->log_level == PAPPL_LOGLEVEL_UNSPEC)
    system->log_level = PAPPL_LOGLEVEL_ERROR;

  if (!system->log_file)
  {
    // Default log file is $TMPDIR/papplUID.log...
    char newlogfile[256];		// Log filename

    snprintf(newlogfile, sizeof(newlogfile), "%s/pappl%d.log", tmpdir, (int)getpid());

    if ((system->log_file = strdup(newlogfile)) == NULL)
      goto fatal;
  }

  system->log_is_syslog = !strcmp(system->log_file, "syslog");

  _papplMutexLock(system, log_mutex);
  _papplLogOpenNoLock(system);
  _papplMutexUnlock(system, log_mutex);

  // Initialize authentication...
  if (system->auth_service && !strcmp(system->auth_service, "none"))
  {
    free(system->auth_service);
    system->auth_service = NULL;
  }

  // Initialize base filters...
  if (!(options & PAPPL_SOPTIONS_NO_FILTERS))
  {
    char	ipptransform[1024];	// Path to ipptransform command

#ifdef HAVE_LIBJPEG
    papplSystemAddMIMEFilter(system, "image/jpeg", "image/pwg-raster", _papplJobFilterJPEG, /*data*/NULL);
    papplSystemAddMIMEInspector(system, "image/jpeg", _papplJobInspectJPEG, /*data*/NULL);
#endif // HAVE_LIBJPEG
#ifdef HAVE_LIBPNG
    papplSystemAddMIMEFilter(system, "image/png", "image/pwg-raster", _papplJobFilterPNG, /*data*/NULL);
    papplSystemAddMIMEInspector(system, "image/png", _papplJobInspectPNG, /*data*/NULL);
#endif // HAVE_LIBPNG

    if (cupsFileFind("ipptransform", getenv("PATH"), /*executable*/true, ipptransform, sizeof(ipptransform)) && (system->ipptransform = strdup(ipptransform)) != NULL)
    {
      // CUPS 3.x has the ipptransform command, which supports conversions to
      // from JPEG, PDF, PNG, and plain text to PCL, PCLm, PDF, PostScript, PWG
      // Raster, and Apple Raster...

      // PDF and text inspectors...
      papplSystemAddMIMEInspector(system, "application/pdf", _papplJobInspectPDF, /*data*/NULL);
      papplSystemAddMIMEInspector(system, "text/plain", _papplJobInspectText, /*data*/NULL);

      // PDF and text to raster...
      papplSystemAddMIMEFilter(system, "application/pdf", "image/pwg-raster", _papplJobFilterRIP, /*data*/NULL);
      papplSystemAddMIMEFilter(system, "text/plain", "image/pwg-raster", _papplJobFilterRIP, /*data*/NULL);

      // Image, PDF, and text to PDF...
      papplSystemAddMIMEFilter(system, "application/pdf", "application/pdf", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/pdf");
      papplSystemAddMIMEFilter(system, "image/jpeg", "application/pdf", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/pdf");
      papplSystemAddMIMEFilter(system, "image/png", "application/pdf", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/pdf");
      papplSystemAddMIMEFilter(system, "text/plain", "application/pdf", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/pdf");

      // Image, PDF, and text to PostScript...
      papplSystemAddMIMEFilter(system, "application/pdf", "application/postscript", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/postscript");
      papplSystemAddMIMEFilter(system, "image/jpeg", "application/postscript", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/postscript");
      papplSystemAddMIMEFilter(system, "image/png", "application/postscript", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/postscript");
      papplSystemAddMIMEFilter(system, "text/plain", "application/postscript", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/postscript");

      // Image, PDF, and text to PCL...
      papplSystemAddMIMEFilter(system, "application/pdf", "application/vnd.hp-pcl", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/vnd.hp-pcl");
      papplSystemAddMIMEFilter(system, "image/jpeg", "application/vnd.hp-pcl", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/vnd.hp-pcl");
      papplSystemAddMIMEFilter(system, "image/png", "application/vnd.hp-pcl", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/vnd.hp-pcl");
      papplSystemAddMIMEFilter(system, "text/plain", "application/vnd.hp-pcl", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/vnd.hp-pcl");

      // Image, PDF, and text to PCLm...
      papplSystemAddMIMEFilter(system, "application/pdf", "application/PCLm", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/PCLm");
      papplSystemAddMIMEFilter(system, "image/jpeg", "application/PCLm", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/PCLm");
      papplSystemAddMIMEFilter(system, "image/png", "application/PCLm", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/PCLm");
      papplSystemAddMIMEFilter(system, "text/plain", "application/PCLm", (pappl_mime_filter_cb_t)_papplJobFilterTransform, (void *)"application/PCLm");
    }
  }

  // Load base localizations...
  _papplLocLoadAll(system);

  if (!(options & PAPPL_SOPTIONS_NO_DNS_SD))
  {
    // Enable DNS-SD...
    system->dns_sd = cupsDNSSDNew((cups_dnssd_error_cb_t)log_dns_sd_error, (void *)system);
  }

  return (system);

  // If we get here, something went wrong...
  fatal:

  papplSystemDelete(system);

  return (NULL);
}


//
// 'papplSystemDelete()' - Delete a system object.
//
// > Note: A system object cannot be deleted while the system is running.
//

void
papplSystemDelete(
    pappl_system_t *system)		// I - System object
{
  size_t	i;			// Looping var
  pappl_printer_t *p;			// Current printer


  if (!system || system->is_running)
    return;

  _papplSystemUnregisterDNSSDNoLock(system);
  _papplSystemStopAllExtCommands(system);

  for (p = (pappl_printer_t *)cupsArrayGetFirst(system->printers); p; p = (pappl_printer_t *)cupsArrayGetNext(system->printers))
    _papplPrinterDelete(p);

  cupsArrayDelete(system->printers);

  if (system->log_fd >= 0 && system->log_fd != 2)
    close(system->log_fd);

  for (i = 0; i < system->num_listeners; i ++)
    httpAddrClose(/*addr*/NULL, system->listeners[i].fd);

  cupsArrayDelete(system->host_aliases);
  cupsArrayDelete(system->filters);
  cupsArrayDelete(system->inspectors);
  cupsArrayDelete(system->links);
  cupsArrayDelete(system->resources);
  cupsArrayDelete(system->localizations);

  _papplSystemCleanSubscriptions(system, true);
  cupsArrayDelete(system->subscriptions);
  cupsCondDestroy(&system->subscription_cond);
  _papplMutexDestroy(system, subscription_mutex);

  cupsArrayDelete(system->timers);

  cupsArrayDelete(system->infra_providers);

  cupsArrayDelete(system->ext_commands);
  cupsArrayDelete(system->ext_readexec);
  cupsArrayDelete(system->ext_readonly);
  cupsArrayDelete(system->ext_readwrite);
  free(system->ext_user);
  free(system->ext_group);

  _papplRWDestroy(system);
  _papplRWDestroyN(system, printers_rwlock);
  _papplMutexDestroy(system, ext_mutex);
  _papplMutexDestroy(system, session_mutex);
  _papplMutexDestroy(system, config_mutex);
  _papplMutexDestroy(system, clients_mutex);
  _papplMutexDestroy(system, log_mutex);
  _papplRWDestroyN(system, timers_rwlock);

  free(system->uuid);
  free(system->name);
  free(system->dns_sd_name);
  free(system->hostname);
  free(system->domain_path);
  free(system->server_header);
  free(system->directory);
  free(system->log_file);
  free(system->subtypes);
  free(system->auth_scheme);
  free(system->auth_service);
  free(system->admin_group);
  free(system->default_print_group);

  free(system);
}


//
// '_papplSystemMakeUUID()' - Make a UUID for a system, printer, or job.
//
// Unlike httpAssembleUUID, this function does not introduce random data for
// printers so the UUIDs are stable.
//

char *					// I - UUID string
_papplSystemMakeUUID(
    pappl_system_t *system,		// I - System
    const char     *printer_name,	// I - Printer name or `NULL` for none
    int            job_id,		// I - Job ID, negative subscription ID, or `0` for none
    char           *buffer,		// I - String buffer
    size_t         bufsize)		// I - Size of buffer
{
  char			data[1024];	// Source string for MD5
  unsigned char		sha256[32];	// SHA-256 digest/sum


  // Build a version 3 UUID conforming to RFC 4122.
  //
  // Start with the SHA2-256 sum of the hostname, port, object name and
  // number, and some random data on the end for jobs (to avoid duplicates).
  if (job_id < 0)			// Negative job ID == subscription ID
    snprintf(data, sizeof(data), "_PAPPL_SUBSCRIPTION_:%s:%d:%s:%d:%08x", system->hostname, system->port, printer_name ? printer_name : "", -job_id, cupsGetRand());
  else if (printer_name && job_id)
    snprintf(data, sizeof(data), "_PAPPL_JOB_:%s:%d:%s:%d:%08x", system->hostname, system->port, printer_name, job_id, cupsGetRand());
  else if (printer_name)
    snprintf(data, sizeof(data), "_PAPPL_PRINTER_:%s:%d:%s", system->hostname, system->port, printer_name);
  else
    snprintf(data, sizeof(data), "_PAPPL_SYSTEM_:%s:%d", system->hostname, system->port);

  cupsHashData("sha2-256", (unsigned char *)data, strlen(data), sha256, sizeof(sha256));

  // Generate the UUID from the SHA-256...
  snprintf(buffer, bufsize, "urn:uuid:%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x", sha256[0], sha256[1], sha256[3], sha256[4], sha256[5], sha256[6], (sha256[10] & 15) | 0x30, sha256[11], (sha256[15] & 0x3f) | 0x40, sha256[16], sha256[20], sha256[21], sha256[25], sha256[26], sha256[30], sha256[31]);

  return (buffer);
}


//
// 'papplSystemRun()' - Run the printer application.
//
// This function runs the printer application, accepting new connections,
// handling requests, and processing jobs as needed.  It returns once the
// system is shutdown, either through an IPP request or `SIGTERM`.
//

void
papplSystemRun(pappl_system_t *system)	// I - System
{
  size_t		i,		// Looping var
			count;		// Number of listeners that fired
  int			pcount,		// Poll count
			ptimeout;	// Poll timeout
  pappl_client_t	*client;	// New client
  char			header[256];	// Server: header value
  size_t		dns_sd_host_changes;
					// Current number of host name changes
  pappl_printer_t	*printer;	// Current printer
  struct timeval	curtime;	// Current time
  time_t		next,		// Next time for scheduling...
			idletime,	// Last time we saw activity
			subtime = 0;	// Subscription checking time
  size_t		jcount;		// Number of active jobs
  _pappl_timer_t	*timer;		// Current timer
  bool			save_changes;	// Save changes?


  // Range check...
  if (!system)
    return;

  if (papplSystemIsRunning(system))
  {
    papplLog(system, PAPPL_LOGLEVEL_FATAL, "Tried to run system when already running.");
    return;
  }

  if (system->num_listeners == 0)
  {
    papplLog(system, PAPPL_LOGLEVEL_FATAL, "Tried to run system without listeners.");
    return;
  }

  if ((system->options & PAPPL_SOPTIONS_INFRA_SERVER) && !system->register_cb)
  {
    papplLog(system, PAPPL_LOGLEVEL_FATAL, "Did not call papplSystemSetRegisterCallback but set PAPPL_SOPTIONS_INFRA_SERVER.");
    return;
  }

  _papplRWLockWrite(system);
  system->is_running = true;
  _papplRWUnlock(system);

  // Add fallback resources...
  papplSystemAddResourceData(system, "/favicon.png", "image/png", icon_md_png, sizeof(icon_md_png));
  papplSystemAddResourceData(system, "/navicon.png", "image/png", icon_sm_png, sizeof(icon_sm_png));
  papplSystemAddResourceString(system, "/style.css", "text/css", style_css);

  if ((system->options & PAPPL_SOPTIONS_WEB_LOG) && system->log_file && strcmp(system->log_file, "-") && strcmp(system->log_file, "syslog"))
  {
    papplSystemAddResourceCallback(system, "/logfile.txt", "text/plain", (pappl_resource_cb_t)_papplSystemWebLogFile, system);
    papplSystemAddResourceCallback(system, "/logs", "text/html", (pappl_resource_cb_t)_papplSystemWebLogs, system);
    papplSystemAddLink(system, _PAPPL_LOC("View Logs"), "/logs", PAPPL_LOPTIONS_LOGGING | PAPPL_LOPTIONS_HTTPS_REQUIRED);
  }

  if (system->options & PAPPL_SOPTIONS_WEB_INTERFACE)
  {
    if (system->options & PAPPL_SOPTIONS_MULTI_QUEUE)
    {
      papplSystemAddResourceCallback(system, "/", "text/html", (pappl_resource_cb_t)_papplSystemWebHome, system);
      papplSystemAddResourceCallback(system, "/addprinter", "text/html", (pappl_resource_cb_t)_papplSystemWebAddPrinter, system);
      papplSystemAddLink(system, _PAPPL_LOC("Add Printer"), "/addprinter", PAPPL_LOPTIONS_PRINTER | PAPPL_LOPTIONS_HTTPS_REQUIRED);
    }
    if (system->options & PAPPL_SOPTIONS_MULTI_QUEUE)
      papplSystemAddResourceCallback(system, "/config", "text/html", (pappl_resource_cb_t)_papplSystemWebConfig, system);
    if (system->options & PAPPL_SOPTIONS_WEB_NETWORK)
    {
      papplSystemAddResourceCallback(system, "/network", "text/html", (pappl_resource_cb_t)_papplSystemWebNetwork, system);
      papplSystemAddLink(system, _PAPPL_LOC("Network"), "/network", PAPPL_LOPTIONS_OTHER | PAPPL_LOPTIONS_HTTPS_REQUIRED);
      if (system->wifi_join_cb && system->wifi_list_cb && system->wifi_status_cb)
        papplSystemAddResourceCallback(system, "/network-wifi", "text/html", (pappl_resource_cb_t)_papplSystemWebWiFi, system);
    }
    if (system->options & PAPPL_SOPTIONS_WEB_SECURITY)
    {
      papplSystemAddResourceCallback(system, "/security", "text/html", (pappl_resource_cb_t)_papplSystemWebSecurity, system);
      papplSystemAddLink(system, _PAPPL_LOC("Security"), "/security", PAPPL_LOPTIONS_OTHER | PAPPL_LOPTIONS_HTTPS_REQUIRED);
    }
    if (system->options & PAPPL_SOPTIONS_WEB_TLS)
    {
      papplSystemAddResourceCallback(system, "/tls-install-crt", "text/html", (pappl_resource_cb_t)_papplSystemWebTLSInstall, system);
      papplSystemAddLink(system, _PAPPL_LOC("Install TLS Certificate"), "/tls-install-crt", PAPPL_LOPTIONS_OTHER | PAPPL_LOPTIONS_HTTPS_REQUIRED);
      papplSystemAddResourceCallback(system, "/tls-new-crt", "text/html", (pappl_resource_cb_t)_papplSystemWebTLSNew, system);
      papplSystemAddLink(system, _PAPPL_LOC("Create New TLS Certificate"), "/tls-new-crt", PAPPL_LOPTIONS_OTHER | PAPPL_LOPTIONS_HTTPS_REQUIRED);
      papplSystemAddResourceCallback(system, "/tls-new-csr", "text/html", (pappl_resource_cb_t)_papplSystemWebTLSNew, system);
      papplSystemAddLink(system, _PAPPL_LOC("Create TLS Certificate Request"), "/tls-new-csr", PAPPL_LOPTIONS_OTHER | PAPPL_LOPTIONS_HTTPS_REQUIRED);
    }
  }

  // Catch important signals...
  papplLog(system, PAPPL_LOGLEVEL_INFO, "Starting system.");

#if !_WIN32
  signal(SIGTERM, _papplSystemSigtermHandler);
  signal(SIGINT, _papplSystemSigtermHandler);
  signal(SIGHUP, sighup_handler);
#endif // !_WIN32

  // Set the server header...
  free(system->server_header);
  if (system->versions[0].name[0])
  {
    char	safe_name[64],		// "Safe" name
		*safe_ptr;		// Pointer into "safe" name

    // Replace spaces and other not-allowed characters in the firmware name
    // with an underscore...
    cupsCopyString(safe_name, system->versions[0].name, sizeof(safe_name));
    for (safe_ptr = safe_name; *safe_ptr; safe_ptr ++)
    {
      if (*safe_ptr <= ' ' || *safe_ptr == '/' || *safe_ptr == 0x7f || (*safe_ptr & 0x80))
        *safe_ptr = '_';
    }

    // Format the server header using the sanitized firmware name and version...
    snprintf(header, sizeof(header), "%s/%s PAPPL/" PAPPL_VERSION " CUPS IPP/2.0", safe_name, system->versions[0].sversion);
  }
  else
  {
    // If no version information is registered, just say "unknown" for the
    // main name...
    cupsCopyString(header, "Unknown PAPPL/" PAPPL_VERSION " CUPS IPP/2.0", sizeof(header));
  }

  if ((system->server_header = strdup(header)) == NULL)
  {
    papplLog(system, PAPPL_LOGLEVEL_FATAL, "Unable to allocate Server header value.");
    system->is_running = false;
    return;
  }

  // Make the static attributes...
  make_attributes(system);

  // Advertise the system via DNS-SD as needed...
  if (system->dns_sd_name)
    _papplSystemRegisterDNSSDNoLock(system);

  // Start up printers...
  _papplRWLockReadN(system, printers_rwlock);
  for (i = 0, count = cupsArrayGetCount(system->printers); i < count; i ++)
  {
    printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

    // Advertise via DNS-SD as needed...
    if (printer->dns_sd_name)
      _papplPrinterRegisterDNSSDNoLock(printer);

    // Start the raw socket listeners as needed...
    if ((system->options & PAPPL_SOPTIONS_RAW_SOCKET) && printer->num_raw_listeners > 0)
    {
      cups_thread_t	tid;		// Thread ID

      papplLogPrinter(printer, PAPPL_LOGLEVEL_DEBUG, "Starting socket listener thread.");

      if ((tid = cupsThreadCreate((void *(*)(void *))_papplPrinterRunRaw, printer)) == CUPS_THREAD_INVALID)
      {
	// Unable to create listener thread...
	papplLogPrinter(printer, PAPPL_LOGLEVEL_ERROR, "Unable to create raw listener thread: %s", strerror(errno));
      }
      else
      {
	// Detach the main thread from the raw thread to prevent hangs...
	cupsThreadDetach(tid);

        _papplRWLockRead(printer);
	while (!printer->raw_active)
	{
	  _papplRWUnlock(printer);
	  _papplRWUnlockN(system, printers_rwlock);

	  usleep(1000);			// Wait for raw thread to start

	  _papplRWLockReadN(system, printers_rwlock);
	  _papplRWLockRead(printer);
	}
	_papplRWUnlock(printer);
      }
    }

    if (printer->proxy_infra_uri)
    {
      cups_thread_t	tid;		// Thread ID

      papplLogPrinter(printer, PAPPL_LOGLEVEL_INFO, "Starting proxy thread for '%s'.", printer->proxy_infra_uri);

      if ((tid = cupsThreadCreate((void *(*)(void *))_papplPrinterRunProxy, printer)) == CUPS_THREAD_INVALID)
      {
	// Unable to create listener thread...
	papplLogPrinter(printer, PAPPL_LOGLEVEL_ERROR, "Unable to create proxy thread: %s", strerror(errno));
      }
      else
      {
	cupsThreadDetach(tid);
      }
    }
  }
  _papplRWUnlockN(system, printers_rwlock);

  // Start the USB gadget as needed...
  if ((system->options & PAPPL_SOPTIONS_USB_PRINTER) && (printer = papplSystemFindPrinter(system, NULL, system->default_printer_id, NULL)) != NULL)
  {
    cups_thread_t	tid;		// Thread ID

    papplLogPrinter(printer, PAPPL_LOGLEVEL_DEBUG, "Starting USB listener thread.");

    if ((tid = cupsThreadCreate((void *(*)(void *))_papplPrinterRunUSB, printer)) == CUPS_THREAD_INVALID)
    {
      // Unable to create USB thread...
      papplLogPrinter(printer, PAPPL_LOGLEVEL_ERROR, "Unable to create USB gadget thread: %s", strerror(errno));
    }
    else
    {
      // Detach the main thread from the USB thread to prevent hangs...
      cupsThreadDetach(tid);

      _papplRWLockRead(printer);
      while (!printer->usb_active)
      {
	_papplRWUnlock(printer);
	usleep(1000);			// Wait for USB thread to start
	_papplRWLockRead(printer);
      }
      _papplRWUnlock(printer);
    }
  }

  // Loop until we are shutdown or have a hard error...
  papplLog(system, PAPPL_LOGLEVEL_DEBUG, "Entering run loop.");

  time(&idletime);

  for (;;)
  {
    if (restart_logging)
    {
      restart_logging = false;
      _papplMutexLock(system, log_mutex);
      _papplLogOpenNoLock(system);
      _papplMutexUnlock(system, log_mutex);
    }

    gettimeofday(&curtime, NULL);

    _papplRWLockRead(system);

    if (_papplSystemGetShutdownTimeNoLock(system))
      next = curtime.tv_sec + 1;
    else if (system->idle_shutdown > 0)
      next = idletime + system->idle_shutdown;
    else
      next = curtime.tv_sec + 30;

    if ((timer = (_pappl_timer_t *)cupsArrayGetFirst(system->timers)) != NULL && timer->next < next)
      next = timer->next;

    if (system->clean_time && system->clean_time < next)
      next = system->clean_time;

    if (subtime < next && cupsArrayGetCount(system->subscriptions) > 0)
      next = subtime;

    _papplRWUnlock(system);

    if (next <= curtime.tv_sec)
      ptimeout = 1;
    else
      ptimeout = 1000 * (int)(next - curtime.tv_sec) - (int)curtime.tv_usec / 1000;

    if ((pcount = poll(system->listeners, (nfds_t)system->num_listeners, ptimeout)) < 0 && errno != EINTR && errno != EAGAIN)
    {
      papplLog(system, PAPPL_LOGLEVEL_ERROR, "Unable to accept new connections: %s", strerror(errno));
      break;
    }
    else if (pcount <= 0)
    {
      // Limit CPU usage
      usleep(1000);
    }
    else
    {
      // Accept client connections as needed...
      time(&idletime);

      for (i = 0; i < (size_t)system->num_listeners; i ++)
      {
	if (system->listeners[i].revents & POLLIN)
	{
	  if ((client = _papplClientCreate(system, (int)system->listeners[i].fd)) != NULL)
	  {
	    cups_thread_t	tid;	// Client thread

	    cupsMutexLock(&system->clients_mutex);
	    system->num_clients ++;
	    cupsMutexUnlock(&system->clients_mutex);

	    // Don't use the client after the thread starts since it may already
	    // have been freed...
	    if ((tid = cupsThreadCreate((void *(*)(void *))_papplClientRun, client)) == CUPS_THREAD_INVALID)
	    {
	      // Unable to create client thread...
	      papplLog(system, PAPPL_LOGLEVEL_ERROR, "Unable to create client thread: %s", strerror(errno));
	      _papplClientDelete(client);
	    }
	    else
	    {
	      cupsThreadDetach(tid);
	    }
	  }
	}
      }
    }

    cupsMutexLock(&system->clients_mutex);

    if (system->num_clients < system->max_clients && !system->listeners[0].events)
    {
      // Resume listening
      for (i = 0; i < system->num_listeners; i ++)
	system->listeners[i].events = POLLIN;
    }
    else if (system->num_clients >= system->max_clients && system->listeners[i].events)
    {
      // Pause listening
      for (i = 0; i < system->num_listeners; i ++)
	system->listeners[i].events = 0;
    }

    cupsMutexUnlock(&system->clients_mutex);

    _papplRWLockRead(system);

    dns_sd_host_changes = cupsDNSSDGetConfigChanges(system->dns_sd);

    if (system->dns_sd_any_collision || system->dns_sd_host_changes != dns_sd_host_changes)
    {
      // Handle name collisions...
      bool		force_dns_sd = system->dns_sd_host_changes != dns_sd_host_changes;
					// Force re-registration?

      if (force_dns_sd)
        _papplSystemSetHostNameNoLock(system, NULL);

      if (system->dns_sd_collision || force_dns_sd)
        _papplSystemRegisterDNSSDNoLock(system);

      _papplRWLockReadN(system, printers_rwlock);
      for (i = 0, count = cupsArrayGetCount(system->printers); i < count; i ++)
      {
	printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

        if (printer->dns_sd_collision || force_dns_sd)
          _papplPrinterRegisterDNSSDNoLock(printer);
      }
      _papplRWUnlockN(system, printers_rwlock);

      system->dns_sd_any_collision = false;
      system->dns_sd_host_changes  = dns_sd_host_changes;
    }

    _papplRWUnlock(system);

    _papplMutexLock(system, config_mutex);
    save_changes = system->config_changes > system->save_changes;
    _papplMutexUnlock(system, config_mutex);

    if (save_changes)
    {
      system->save_changes = system->config_changes;

      if (system->save_cb)
      {
        // Save the configuration...
	(system->save_cb)(system, system->save_cbdata);
      }
    }

    _papplRWLockRead(system);
    if (system->idle_shutdown && (time(NULL) - idletime) >= system->idle_shutdown)
    {
      // Possible idle shutdown...
      _papplRWLockReadN(system, printers_rwlock);
      for (i = 0, count = cupsArrayGetCount(system->printers), jcount = 0; i < count && jcount == 0; i ++)
      {
	printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

        _papplRWLockRead(printer);
        jcount += cupsArrayGetCount(printer->active_jobs);
        _papplRWUnlock(printer);
      }
      _papplRWUnlockN(system, printers_rwlock);

      if (jcount == 0)
      {
        // No processing jobs, OK to idle exit...
	_papplRWUnlock(system);
	papplLog(system, PAPPL_LOGLEVEL_DEBUG, "Idle shutdown.");
	break;
      }
      else
      {
        // Processing jobs, check again in 5 seconds...
	papplLog(system, PAPPL_LOGLEVEL_DEBUG, "No idle shutdown - %lu job(s) in queue.", (unsigned long)jcount);
	idletime += 5;
      }
    }

    if (_papplSystemGetShutdownTimeNoLock(system))
    {
      // Shutdown requested, see if we can do so safely...
      if ((time(NULL) - _papplSystemGetShutdownTimeNoLock(system)) > _PAPPL_SIGNAL_TIME)
      {
	// Force shutdown after 60 seconds
        _papplRWUnlock(system);
        break;
      }

      // Otherwise shutdown immediately if there are no more active jobs...
      _papplRWLockReadN(system, printers_rwlock);
      for (i = 0, count = cupsArrayGetCount(system->printers); i < count; i ++)
      {
	printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

	if (printer->processing_job)
	  break;
      }
      _papplRWUnlockN(system, printers_rwlock);
      _papplRWUnlock(system);

      if (i >= count)
        break;
    }
    else
    {
      _papplRWUnlock(system);
    }

    // Run any timers...
    _papplRWLockWriteN(system, timers_rwlock);
    gettimeofday(&curtime, NULL);

    for (timer = (_pappl_timer_t *)cupsArrayGetFirst(system->timers); timer; timer = (_pappl_timer_t *)cupsArrayGetNext(system->timers))
    {
      if (timer->next > curtime.tv_sec)
        break;

      if ((timer->cb)(system, timer->cb_data) && timer->interval)
	timer->next += timer->interval;
      else
        cupsArrayRemove(system->timers, timer);
    }
    _papplRWUnlockN(system, timers_rwlock);

    // Clean out old jobs and subscriptions...
    if (system->clean_time && curtime.tv_sec >= system->clean_time)
      papplSystemCleanJobs(system);

    if (curtime.tv_sec >= subtime)
    {
      _papplSystemCleanSubscriptions(system, false);
      subtime = curtime.tv_sec + 10;
    }
  }

  papplLog(system, PAPPL_LOGLEVEL_INFO, "Shutting down system.");

  _papplRWLockWrite(system);

  ippDelete(system->attrs);
  system->attrs = NULL;

  if (system->dns_sd_name)
    _papplSystemUnregisterDNSSDNoLock(system);

  _papplRWLockReadN(system, printers_rwlock);
  for (i = 0, count = cupsArrayGetCount(system->printers); i < count; i ++)
  {
    printer = (pappl_printer_t *)cupsArrayGetElement(system->printers, i);

    // Remove advertising via DNS-SD as needed...
    if (printer->dns_sd_name)
      _papplPrinterUnregisterDNSSDNoLock(printer);
  }
  _papplRWUnlockN(system, printers_rwlock);

  system->is_running = false;

  _papplRWUnlock(system);

  _papplMutexLock(system, config_mutex);
  save_changes = system->config_changes > system->save_changes;
  _papplMutexUnlock(system, config_mutex);

  if (save_changes)
  {
    system->save_changes = system->config_changes;

    if (system->save_cb)
    {
      // Save the configuration...
      (system->save_cb)(system, system->save_cbdata);
    }
  }

  if ((system->options & PAPPL_SOPTIONS_USB_PRINTER) && (printer = papplSystemFindPrinter(system, NULL, system->default_printer_id, NULL)) != NULL)
  {
    // Wait for the USB gadget thread(s) to complete...
    _papplRWLockRead(printer);
    while (printer->usb_active)
    {
      _papplRWUnlock(printer);
      usleep(100000);
      _papplRWLockRead(printer);
    }
    _papplRWUnlock(printer);
  }
}


//
// 'papplSystemShutdown()' - Shutdown the system.
//
// This function tells the system to perform an orderly shutdown of all printers
// and to terminate the main loop.
//

void
papplSystemShutdown(
    pappl_system_t *system)		// I - System
{
  if (system && !system->shutdown_time)
    system->shutdown_time = time(NULL) + 60 - _PAPPL_SIGNAL_TIME;
}


//
// 'log_dns_sd_error()' - Log a DNS-SD error.
//

static void
log_dns_sd_error(
    pappl_system_t *system,		// I - System
    const char     *message)		// I - Error message
{
  papplLog(system, PAPPL_LOGLEVEL_ERROR, "[DNS-SD] %s", message);
}


//
// 'make_attributes()' - Make the static attributes for the system.
//

static void
make_attributes(pappl_system_t *system)	// I - System
{
  static const char * const charset[] =	// charset-supported values
  {
    "us-ascii",
    "utf-8"
  };
  static const char * const ipp_versions[] =
  {					// ipp-versions-supported values
    "1.1",
    "2.0"
  };
  static const int	operations[] =	// operations-supported values
  {
    IPP_OP_GET_PRINTER_ATTRIBUTES,
    IPP_OP_GET_SUBSCRIPTION_ATTRIBUTES,
    IPP_OP_GET_SUBSCRIPTIONS,
    IPP_OP_RENEW_SUBSCRIPTION,
    IPP_OP_CANCEL_SUBSCRIPTION,
    IPP_OP_GET_NOTIFICATIONS,
    IPP_OP_CREATE_PRINTER,
    IPP_OP_DELETE_PRINTER,
    IPP_OP_GET_PRINTERS,
    IPP_OP_CREATE_SYSTEM_SUBSCRIPTIONS,
    IPP_OP_DISABLE_ALL_PRINTERS,
    IPP_OP_ENABLE_ALL_PRINTERS,
    IPP_OP_GET_SYSTEM_ATTRIBUTES,
    IPP_OP_GET_SYSTEM_SUPPORTED_VALUES,
    IPP_OP_PAUSE_ALL_PRINTERS,
    IPP_OP_PAUSE_ALL_PRINTERS_AFTER_CURRENT_JOB,
    IPP_OP_RESUME_ALL_PRINTERS,
    IPP_OP_SET_SYSTEM_ATTRIBUTES,
    IPP_OP_SHUTDOWN_ALL_PRINTERS,
    IPP_OP_CUPS_GET_DEFAULT,
    IPP_OP_CUPS_GET_PRINTERS,
    PAPPL_IPP_OP_FIND_DEVICES,
    PAPPL_IPP_OP_FIND_DRIVERS,
    PAPPL_IPP_OP_CREATE_PRINTERS
  };
  static const char * const printer_creation_attributes_supported[] =
  {					// "printer-creation-attributes-supported" Values
    "copies-default",
    "finishings-col-default",
    "finishings-default",
    "media-col-default",
    "media-default",
    "orientation-requested-default",
    "print-color-mode-default",
    "print-content-optimize-default",
    "print-quality-default",
    "printer-contact-col",
    "printer-device-id",
    "printer-dns-sd-name",
    "printer-geo-location",
    "printer-location",
    "printer-name",
    "printer-resolution-default",
    "smi55357-device-uri",
    "smi55357-driver"
  };
  static const char * const system_mandatory_printer_attributes[] =
  {					// "system-mandatory-printer-attributes" values
    "printer-name",
    "smi55357-device-uri",
    "smi55357-driver"
  };
  static const char * const system_settable_attributes_supported[] =
  {					// "system-settable-attributes-supported" values
    "system-contact-col",
    "system-default-printer-id",
    "system-dns-sd-name",
    "system-geo-location",
    "system-location",
    "system-name",
    "system-organization",
    "system-organizational-unit"
  };


  system->attrs = ippNew();

  // charset-configured
  ippAddString(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_CHARSET), "charset-configured", NULL, "utf-8");

  // charset-supported
  ippAddStrings(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_CHARSET), "charset-supported", sizeof(charset) / sizeof(charset[0]), NULL, charset);

  // generated-natural-language-supported
  ippAddString(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_LANGUAGE), "generated-natural-language-supported", NULL, "en");

  // ipp-versions-supported
  ippAddStrings(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "ipp-versions-supported", (int)(sizeof(ipp_versions) / sizeof(ipp_versions[0])), NULL, ipp_versions);

  // natural-language-configured
  ippAddString(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_LANGUAGE), "natural-language-configured", NULL, "en");

  // notify-events-default
  ippAddString(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "notify-events-default", NULL, "job-completed");

  // notify-events-supported
  ippAddStrings(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "notify-events-supported", (int)(sizeof(_papplEvents) / sizeof(_papplEvents[0])), NULL, _papplEvents);

  // notify-lease-duration-default
  ippAddInteger(system->attrs, IPP_TAG_SYSTEM, IPP_TAG_INTEGER, "notify-lease-duration-default", PAPPL_LEASE_DEFAULT);

  // notify-lease-duration-supported
  ippAddRange(system->attrs, IPP_TAG_SYSTEM, "notify-lease-duration-supported", 0, PAPPL_LEASE_MAX);

  // notify-max-events-supported
  ippAddInteger(system->attrs, IPP_TAG_SYSTEM, IPP_TAG_INTEGER, "notify-max-events-supported", PAPPL_MAX_EVENTS);

  // notify-pull-method-supported
  ippAddString(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "notify-pull-method-supported", NULL, "ippget");

  // operations-supported
  ippAddIntegers(system->attrs, IPP_TAG_SYSTEM, IPP_TAG_ENUM, "operations-supported", (int)(sizeof(operations) / sizeof(operations[0])), operations);

  // printer-creation-attributes-supported
  ippAddStrings(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "printer-creation-attributes-supported", (int)(sizeof(printer_creation_attributes_supported) / sizeof(printer_creation_attributes_supported[0])), NULL, printer_creation_attributes_supported);

  // smi55357-device-uri-schemes-supported
  _papplDeviceAddSupportedSchemes(system->attrs);

  // system-mandatory-printer-attributes
  ippAddStrings(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "system-mandatory-printer-attributes", (int)(sizeof(system_mandatory_printer_attributes) / sizeof(system_mandatory_printer_attributes[0])), NULL, system_mandatory_printer_attributes);

  // system-settable-attributes-supported
  ippAddStrings(system->attrs, IPP_TAG_SYSTEM, IPP_CONST_TAG(IPP_TAG_KEYWORD), "system-settable-attributes-supported", (int)(sizeof(system_settable_attributes_supported) / sizeof(system_settable_attributes_supported[0])), NULL, system_settable_attributes_supported);
}


//
// 'sighup_handler()' - SIGHUP handler
//

static void
sighup_handler(int sig)			// I - Signal (ignored)
{
  (void)sig;

  restart_logging = true;
}

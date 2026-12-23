Changes in PAPPL
================

v1.4.14 - YYYY-MM-DD
--------------------

- SECURITY-5.5: Fixed a hang and eventual out of memory crash with multiple
  subscriptions (GHSA-32m3-mgjc-h7cr)
- SECURITY-3.3: Fixed validation of job creation request attribute groups that
  allowed invalid values to get through (GHSA-p26g-8x48-74jq)
- SECURITY-3.3: Added missing validation of the orientation-requested-default
  attribute (GHSA-prgm-7p9m-mv3x)
- SECURITY-3.3: Fixed scaled image printing issues (GHSA-hhfj-7q47-59jw,
  GHSA-rwq7-c3hf-6q2g)
- SECURITY-2.5: Fixed race condition between two raster jobs
  (GHSA-m8px-5vrp-r2v3)
- Dropped the "server-hostname" option for printer applications since all it
  did was set the system hostname (Issue #460)
- Updated signal shutdown handling to force a shutdown within 9 seconds and
  reflect the signal shutdown in `papplSystemIsShutdown` (Issue #470)
- Updated `papplPrinterGetDriverAttributes` to return a deep copy (Issue #484)
- Fixed listener throttling (Issue #457)
- Fixed Send-Document requests containing an empty document (Issue #458)
- Fixed job-hold-until support (Issue #459)
- Fixed a job purge regression when documents take longer than 60 seconds to be
  submitted (Issue #465)
- Fixed `papplClientGetForm` validation code (Issue #467)
- Fixed handling of overly large SNMP integer values (Issue #467)
- Fixed spool file/directory permissions (Issue #468)
- Fixed the saved printer state when a printer is stopped because it is unable
  to contact the device (Issue #469)
- Fixed HTTP timeout handling of in-progress jobs (Issue #474)
- Fixed the URL for the "Cancel All Jobs" button (Issue #478)
- Fixed `papplLocGetString` crashing with a `NULL` key string (Issue #486)
- Fixed Send-Document requests against closed jobs.
- Fixed SNMP supply levels for out-of-range values.


v1.4.13 - 2026-11-27
--------------------

- SECURITY-4.3: Fixed a bug in Release-Job for jobs without a document
  (GHSA-q2q8-6pq2-j2rp)
- SECURITY-3.1: Fixed a multipart form data parsing bug (GHSA-r3w6-72jx-qfpx)
- SECURITY-3.1: Fixed a race condition that allowed a job to be processed and
  freed twice (GHSA-9w48-3pcp-4vhf)
- Added `papplSystemSetHostNameCallback` function to provide an alternate way
  to record host name changes on the local system.
- Added a HTTP timeout for in-progress requests.
- Updated the default "document-format-preferred" value to take into account
  the native driver format (Issue #445)
- Updated to map a `NULL` print group to unauthenticated printing (Issue #450)
- Updated Host: header validation to handle more cases.
- Fixed `papplDeviceWrite` which could produce a 0-length write call that was
  problematic for some USB printers (Issue #434)
- Fixed issues with password authentication in the web interface (Issue #435)
- Fixed Set-Printer-Attributes for some attributes (Issue #440)
- Fixed a buffering issue in the HTTP monitor for USB gadget printing
  (Issue #440)
- Fixed a SNMP issue for invalid OIDs (Issue #440)
- Fixed document-format validation for Print-Job/Send-Document requests
  (Issue #444)
- Fixed support for `PAPPL_SOPTIONS_WEB_REMOTE` (Issue #447)
- Fixed a potential busy loop in `papplSystemRun` (Issue #449)
- Fixed delayed shutdown while waiting for devices (Issue #451)
- Fixed the default hostname assigned by `papplSystemSetHostName` (Issue #452)
- Fixed a crash when running a server in the background on Windows (Issue #455)
- Fixed a potential string overrun issue when loading .strings files.
- Fixed non-mDNS hostname support.
- Fixed a compatibility issue with older versions of Android.
- Fixed ECDSA P256 certificate generation with OpenSSL.


v1.4.12 - 2026-08-20
--------------------

- SECURITY-4.3: Added overflow protection to the dithering code paths
  (GHSA-p9wg-4p56-7xp6)
- SECURITY-3.3: Added overflow protection for setting ready media values
  (GHSA-g59w-rq3j-wfj3)
- Added logging of the USB port status byte for USB-connected printers.
- Now clear USB errors after a failed get device ID request.
- Updated poll error handling and forced sleep to be consistent throughout.
- Now close HTTP connections immediately after returning an error (Issue #431)
- Fixed a locking issue when deleting a printer (Issue #433)


v1.4.11 - 2026-06-05
--------------------

- Updated the programmer's manual (Issue #418, Issue #419)
- Updated Set-Printer-Attributes validations checks.
- Fixed builds on FreeBSD and other systems without a sys/statfs.h header
  (Issue #411)
- Fixed a deadlock issue in the USB gadget shutdown code (Issue #417)
- Fixed a truncation bug when decoding SNMP string values.
- Fixed the handling of the finishings option.


v1.4.10 - 2025-12-26
--------------------

- Changed the preferred/first printer URI to use the "ipps" scheme.
- Updated the USB serial number code to better support non-compliant printers
  such as those from DYMO (Issue #396)
- Now show the default and supported "output-bin" options (Issue #393)
- Now suppress a duplicate 'auto' value for "media-source-supported" to work
  around a bug in the legacy-printer-app (Issue #394)
- Now log the TLS version and cipher suite, when available.
- Now create spool files with read-only permissions.
- Now support setting "media-ready" with the modify sub-command (Issue #395)
- Fixed attribute copying issue from multiple client threads (Issue #390)
- Fixed driver validation for raw printing (Issue #391)
- Fixed PNG looping issue (Issue #398)
- Fixed default IPv6 listener (Issue #401)
- Fixed builds against the latest libcups (Issue #403)
- Fixed a deadlock issue in the web interface (Issue #406)


v1.4.9 - 2025-03-20
-------------------

- Fixed a bug in job event notifications.
- Fixed a bug that would delay shutdown by 60 seconds.
- Fixed some notification bugs.
- Fixed validation error checking bug in `papplPrinterCreate` (Issue #385)
- Fixed page number that is passed to the raster endpage function.
- Disabled raw socket support on Windows.


v1.4.8 - 2024-11-14
-------------------

- SECURITY: The web interface password didn't work properly (Issue #373)
- Now use the "listen-hostname" hostname as system hostname if a name is
  specified (Issue #369)


v1.4.7 - 2024-08-15
-------------------

- PAM-based authentication did not work on Linux due to a glibc incompatibility
  (Issue #343)
- Fixed the web interface for setting the admin and print groups (Issue #356)
- Fixed the web interface for adding network printers on non-standard port
  numbers (Issue #360)
- Fixed some USB gadget error conditions.
- Fixed the Wi-Fi configuration web page.
- Fixed a logging deadlock issue.
- Fixed some threading issues.
- Fixed how PAPPL responds to an unsupported request character set.
- Fixed the "no-tls" server option.


v1.4.6 - 2024-02-09
-------------------

- Fixed reporting of "printer-strings-languages-supported" attribute
  (Issue #328)
- Fixed saving of "print-darkness-default" and "print-speed-default" values
  (Issue #330 and #337)
- Fixed incoming "raw" print socket support (Issue #331 and #338)
- Fixed web interface support for "printer-darkness" (Issue #333)
- Fixed some issues discovered by OpenScanHub (Issue #335)
- Fixed localization of command-line (main loop) interface.


v1.4.5 - 2024-01-26
-------------------

- Fixed `--disable-libpam` configure option.
- Fixed support for "finishings", "output-bin", and "sides" options.
- Fixed IEEE-1284 device ID generation code.
- Fixed crash in retrofit printer application (Issue #322)
- Fixed some Coverity-detected threading issues.


v1.4.4 - 2023-12-21
-------------------

- Fixed "printer-settable-attributes-supported" value (Issue #311)
- Fixed `-n` support for setting number of copies (Issue #312)
- Fixed `papplPrinterSetDriverDefaults` didn't set the
  "orientation-requested-default" value (Issue #313)
- Fixed job file preservation logic.
- Fixed builds against current libcups3.


v1.4.3 - 2023-11-15
-------------------

- Added "smi55357-device-uri" and "smi55357-driver" Printer Status attributes
  to Get-Printer-Attributes responses.
- Fixed missing mutex unlock in DNS-SD code (Issue #299)
- Fixed "printer-id" value for new printers (Issue #301)
- Fixed DNS-SD device list crash (Issue #302)
- Fixed Set-Printer-Attributes for "output-bin-default" and "sides-default"
  (Issue #305)
- Fixed default "copies" value with `papplJobCreateWithFile`.


v1.4.2 - 2023-10-16
-------------------

- Fixed potential crash while listing devices (Issue #296)
- Fixed potential deadlock issue (Issue #297)
- Fixed loading of previous state (Issue #298)


v1.4.1 - 2023-10-10
-------------------

- Fixed typos in the names of the `papplJobResume` and `papplJobSuspend`
  functions (Issue #295)


v1.4.0 - 2023-09-28
-------------------

- Added support for "job-retain-until" (Issue #14)
- Added new PAPPL-Create-Printers operation, and the PAPPL mainloop API now
  auto-adds local printers the first time a server is run (Issue #245)
- Added new `papplDeviceRemoveScheme` and `papplDeviceRemoveTypes` APIs to
  disable unwanted device types (Issue #259)
- Added support for suspending and resuming jobs at copy boundaries (Issue #266)
- Added support for server configuration files (Issue #279)
- Now preserve the paused state of printers (Issue #286)
- Fixed reporting of "xxx-k-octet-supported" attributes.
- Fixed printing of 1/2/4-bit grayscale PNG images (Issue #267)
- Fixed USB serial number for DYMO printers (Issue #271)
- Fixed a potential buffer overflow in the logging code (Issue #272)
- Fixed DNS-SD advertisements when the server name is set to "localhost"
  (Issue #274)
- Fixed hostname change detection when using mDNSResponder (Issue #282)
- Fixed authentication cookie comparisons for simple password mode.
- Fixed a potential time-of-use issue with PAPPL-created directories.
- Fixed handling of trailing '%' in log format strings.
- Updated the `options` sub-command to list vendor options and values
  (Issue #255)
- Updated web interface to show the age of jobs (Issue #256)
- Updated "devices" sub-command to have the PAPPL server find the devices
  instead of doing it directly (Issue #262)
- Updated default logging to be less chatty (Issue #270)
- Updated the Wi-Fi configuration page to support hidden networks.
- Updated the Wi-Fi configuration page reload time to 30 seconds.
- Updated TLS certificate generation to support more types of certificates and
  to use modern OpenSSL/GNU TLS APIs.

//
// Private base definitions for the Printer Application Framework
//
// Copyright © 2019-2026 by Michael R Sweet.
//
// Licensed under Apache License v2.0.  See the file "LICENSE" for more
// information.
//

#ifndef _PAPPL_BASE_PRIVATE_H_
#  define _PAPPL_BASE_PRIVATE_H_
#  include <config.h>
#  include "base.h"
#  include <limits.h>
#  include <sys/stat.h>
#  include <cups/dnssd.h>
#  include <cups/oauth.h>
#  include <cups/thread.h>
#  if _WIN32
#    include <winreg.h>
#    include "win32-gettimeofday.h"
#    include "win32-socket.h"
#    define getuid()	0
#  else // !_WIN32
#    include <time.h>
#    include <sys/time.h>
#    include <grp.h>
#    include <poll.h>
#    include <sys/fcntl.h>
#    include <sys/wait.h>
extern char **environ;
#    define O_BINARY	0		// I hate Windows...
#  endif // _WIN32


//
// The CUPS API is changed in CUPS v3...
//

#  if CUPS_VERSION_MAJOR < 3
#    define CUPS_BOOL_FALSE	0
#    define CUPS_BOOL_TRUE	1
#    define CUPS_ENCODING_ISO8859_1	CUPS_ISO8859_1
#    define CUPS_ENCODING_JIS_X0213	CUPS_JIS_X0213
#    define cups_bool_t int
#    define cups_len_t int
#    define cups_utf8_src_t char
#    define cups_page_header_t cups_page_header2_t
#    define cupsArrayNew cupsArrayNew3
#    define cupsLangGetName(lang)	lang->language
#    define cupsRasterReadHeader cupsRasterReadHeader2
#    define cupsRasterWriteHeader cupsRasterWriteHeader2
#    define httpAddrConnect httpAddrConnect2
#    define httpConnect httpConnect2
#    define httpGetDateString httpGetDateString2
#    define httpRead httpRead2
#    define httpWrite httpWrite2
#    define httpWriteResponse(http,code) (httpWriteResponse(http,code) == 0)
#    define IPP_NUM_CAST (int)
#    define cupsParseOptions cupsParseOptions2
#    define httpDecode64 httpDecode64_3
#    define httpEncode64 httpEncode64_3
#  else
#    define CUPS_BOOL_FALSE	false
#    define CUPS_BOOL_TRUE	true
#    define cups_bool_t bool
#    define cups_len_t size_t
#    define cups_utf8_t char
#    define cups_utf8_src_t char
#    define IPP_NUM_CAST (size_t)
#  endif // CUPS_VERSION_MAJOR < 3


//
// Macros...
//

#  ifdef DEBUG
#    define _PAPPL_DEBUG(...) fprintf(stderr, __VA_ARGS__)

#    define _papplMutexDestroy(obj,which) fprintf(stderr, "%p/%s:%d: destroy %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsMutexDestroy(&obj->which)
#    define _papplMutexInit(obj,which) fprintf(stderr, "%p/%s:%d: init %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsMutexInit(&obj->which)
#    define _papplMutexLock(obj,which) fprintf(stderr, "%p/%s:%d: lock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsMutexLock(&obj->which)
#    define _papplMutexUnlock(obj,which)  fprintf(stderr, "%p/%s:%d: unlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsMutexUnlock(&obj->which)

#    define _papplRWDestroy(obj) fprintf(stderr, "%p/%s:%d: destroy %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), cupsRWDestroy(&obj->rwlock)
#    define _papplRWInit(obj) fprintf(stderr, "%p/%s:%d: init %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), cupsRWInit(&obj->rwlock)
#    define _papplRWLockRead(obj) fprintf(stderr, "%p/%s:%d: rdlock %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), cupsRWLockRead(&obj->rwlock)
#    define _papplRWLockWrite(obj) fprintf(stderr, "%p/%s:%d: wrlock %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), cupsRWLockWrite(&obj->rwlock)
#    define _papplRWUnlock(obj) fprintf(stderr, "%p/%s:%d: unlock %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), cupsRWUnlock(&obj->rwlock)

#    define _papplRWDestroyN(obj,which) fprintf(stderr, "%p/%s:%d: destroy %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsRWDestroy(&obj->which)
#    define _papplRWInitN(obj,which) fprintf(stderr, "%p/%s:%d: init %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsRWInit(&obj->which)
#    define _papplRWLockReadN(obj,which) fprintf(stderr, "%p/%s:%d: rdlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsRWLockRead(&obj->which)
#    define _papplRWLockWriteN(obj,which) fprintf(stderr, "%p/%s:%d: wrlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsRWLockWrite(&obj->which)
#    define _papplRWUnlockN(obj,which) fprintf(stderr, "%p/%s:%d: unlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), cupsRWUnlock(&obj->which)

#  else
#    define _PAPPL_DEBUG(...)

#    define _papplMutexDestroy(obj,which) cupsMutexDestroy(&obj->which)
#    define _papplMutexInit(obj,which) cupsMutexInit(&obj->which)
#    define _papplMutexLock(obj,which) cupsMutexLock(&obj->which)
#    define _papplMutexUnlock(obj,which) cupsMutexUnlock(&obj->which)

#    define _papplRWDestroy(obj) cupsRWDestroy(&obj->rwlock)
#    define _papplRWInit(obj) cupsRWInit(&obj->rwlock)
#    define _papplRWLockRead(obj) cupsRWLockRead(&obj->rwlock)
#    define _papplRWLockWrite(obj) cupsRWLockWrite(&obj->rwlock)
#    define _papplRWUnlock(obj) cupsRWUnlock(&obj->rwlock)

#    define _papplRWDestroyN(obj,which) cupsRWDestroy(&obj->which)
#    define _papplRWInitN(obj,which) cupsRWInit(&obj->which)
#    define _papplRWLockReadN(obj,which) cupsRWLockRead(&obj->which)
#    define _papplRWLockWriteN(obj,which) cupsRWLockWrite(&obj->which)
#    define _papplRWUnlockN(obj,which) cupsRWUnlock(&obj->which)
#  endif // DEBUG

#  define _PAPPL_LOC(s) s
#  define _PAPPL_LOOKUP_STRING(bit,strings) _papplLookupString(bit, sizeof(strings) / sizeof(strings[0]), strings)
#  define _PAPPL_LOOKUP_VALUE(keyword,strings) _papplLookupValue(keyword, sizeof(strings) / sizeof(strings[0]), strings)


//
// Macros to implement a simple Fibonacci sequence for variable back-off...
//

#  define _PAPPL_FIB_NEXT(v) (((((v >> 8) + (v & 255) - 1) % 60) + 1) | ((v & 255) << 8))
#  define _PAPPL_FIB_VALUE(v) (v & 255)



//
// Types and structures...
//

typedef struct _pappl_attr_s		// Input attribute structure
{
  const char	*name;			// Attribute name
  ipp_tag_t	value_tag;		// Value tag
  size_t	max_count;		// Max number of values
} _pappl_attr_t;

typedef struct _pappl_ipp_filter_s	// Attribute filter
{
  cups_array_t		*ra;			// Requested attributes
  ipp_tag_t		group_tag;		// Group to copy
} _pappl_ipp_filter_t;

typedef struct _pappl_link_s		// Web interface navigation link
{
  char			*label,			// Label
			*path_or_url;		// Path or URL
  pappl_loptions_t	options;		// Link options
} _pappl_link_t;

typedef struct _pappl_odevice_s _pappl_odevice_t;
					// Output device


//
// Utility functions...
//

extern ipp_t		*_papplContactExport(pappl_contact_t *contact) _PAPPL_PRIVATE;
extern void		_papplContactImport(ipp_t *col, pappl_contact_t *contact) _PAPPL_PRIVATE;
extern void		_papplCopyAttributes(ipp_t *to, ipp_t *from, cups_array_t *ra, ipp_tag_t group_tag, bool quickcopy) _PAPPL_PRIVATE;
extern bool		_papplIsEqual(const char *a, const char *b) _PAPPL_PRIVATE;
extern const char	*_papplLookupString(unsigned bit, size_t num_strings, const char * const *strings) _PAPPL_PRIVATE;
extern size_t		_papplLookupStrings(unsigned value, size_t max_keywords, char *keywords[], size_t num_strings, const char * const *strings) _PAPPL_PRIVATE;
extern unsigned		_papplLookupValue(const char *keyword, size_t num_strings, const char * const *strings) _PAPPL_PRIVATE;


#endif // !_PAPPL_BASE_PRIVATE_H_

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
#  if _WIN32
#    include <winreg.h>
#    include "win32-gettimeofday.h"
#    include "win32-pthread.h"
#    include "win32-socket.h"
#    define getuid()	0
#  else // !_WIN32
#    include <time.h>
#    include <sys/time.h>
#    include <grp.h>
#    include <poll.h>
#    include <pthread.h>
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
#    if CUPS_VERSION_MINOR < 3
#      define HTTP_STATUS_FOUND (http_status_t)302
#    endif // CUPS_VERSION_MINOR < 3
#    if CUPS_VERSION_MINOR < 5
#      define cups_b64len_t int
#      define cupsArrayGetCount cupsArrayCount
#      define cupsArrayGetElement(a,n) cupsArrayIndex(a,(int)n)
#      define cupsArrayGetFirst cupsArrayFirst
#      define cupsArrayGetLast cupsArrayLast
#      define cupsArrayGetNext cupsArrayNext
#      define cupsArrayGetPrev cupsArrayPrev
#      define cupsCreateTempFd(prefix,suffix,buffer,bufsize) cupsTempFd(buffer,bufsize)
#      define cupsGetError cupsLastError
#      define cupsGetErrorString cupsLastErrorString
#      define cupsGetUser cupsUser
static inline int cupsParseOptions2(const char *s, const char **end, int num_options, cups_option_t **options) { (void)end; return (cupsParseOptions(s, num_options, options)); }
#      define cupsParseOptions cupsParseOptions2
#      define cupsRasterGetErrorString cupsRasterErrorString
#      define httpAddrGetFamily httpAddrFamily
#      define httpAddrGetLength httpAddrLength
#      define httpAddrGetString httpAddrString
#      define httpAddrIsLocalhost httpAddrLocalhost
#      define httpConnectAgain httpReconnect2
#      define httpDecode64(out,outlen,in,end) httpDecode64_2(out,outlen,in)
#      define httpEncode64(out,outlen,in,inlen,url) httpEncode64_2(out,outlen,in,inlen)
#      define httpGetError httpError
#      define httpSetEncryption(http,e) (httpEncryption(http,e)>=0)
#      define httpStatusString httpStatus
#      define ippGetFirstAttribute ippFirstAttribute
#      define ippGetLength ippLength
#      define ippGetNextAttribute ippNextAttribute
typedef cups_array_func_t cups_array_cb_t;
typedef cups_acopy_func_t cups_acopy_cb_t;
typedef cups_afree_func_t cups_afree_cb_t;
typedef cups_raster_iocb_t cups_raster_cb_t;
typedef ipp_copycb_t ipp_copy_cb_t;
#    else
#      define cups_b64len_t size_t
#      define cupsParseOptions cupsParseOptions2
#      define httpDecode64 httpDecode64_3
#      define httpEncode64 httpEncode64_3
#    endif // CUPS_VERSION_MINOR < 5
#  else
#    define CUPS_BOOL_FALSE	false
#    define CUPS_BOOL_TRUE	true
#    define cups_b64len_t size_t
#    define cups_bool_t bool
#    define cups_len_t size_t
#    define cups_utf8_t char
#    define IPP_NUM_CAST (size_t)
#  endif // CUPS_VERSION_MAJOR < 3


//
// Macros...
//

#  ifdef DEBUG
#    define _PAPPL_DEBUG(...) fprintf(stderr, __VA_ARGS__)

#    define _papplMutexDestroy(obj,which) fprintf(stderr, "%p/%s:%d: destroy %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_mutex_destroy(&obj->which)
#    define _papplMutexInit(obj,which) fprintf(stderr, "%p/%s:%d: init %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_mutex_init(&obj->which, NULL)
#    define _papplMutexLock(obj,which) fprintf(stderr, "%p/%s:%d: lock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_mutex_lock(&obj->which)
#    define _papplMutexUnlock(obj,which)  fprintf(stderr, "%p/%s:%d: unlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_mutex_unlock(&obj->which)

#    define _papplRWDestroy(obj) fprintf(stderr, "%p/%s:%d: destroy %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), pthread_rwlock_destroy(&obj->rwlock)
#    define _papplRWInit(obj) fprintf(stderr, "%p/%s:%d: init %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), pthread_rwlock_init(&obj->rwlock, NULL)
#    define _papplRWLockRead(obj) fprintf(stderr, "%p/%s:%d: rdlock %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), pthread_rwlock_rdlock(&obj->rwlock)
#    define _papplRWLockWrite(obj) fprintf(stderr, "%p/%s:%d: wrlock %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), pthread_rwlock_wrlock(&obj->rwlock)
#    define _papplRWUnlock(obj) fprintf(stderr, "%p/%s:%d: unlock %p(%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)obj, obj->name), pthread_rwlock_unlock(&obj->rwlock)

#    define _papplRWDestroyN(obj,which) fprintf(stderr, "%p/%s:%d: destroy %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_rwlock_destroy(&obj->which)
#    define _papplRWInitN(obj,which) fprintf(stderr, "%p/%s:%d: init %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_rwlock_init(&obj->which, NULL)
#    define _papplRWLockReadN(obj,which) fprintf(stderr, "%p/%s:%d: rdlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_rwlock_rdlock(&obj->which)
#    define _papplRWLockWriteN(obj,which) fprintf(stderr, "%p/%s:%d: wrlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_rwlock_wrlock(&obj->which)
#    define _papplRWUnlockN(obj,which) fprintf(stderr, "%p/%s:%d: unlock %p(%s.%s)\n", (void *)pthread_self(), __func__, __LINE__, (void *)&obj->which, obj->name, #which), pthread_rwlock_unlock(&obj->which)
#  else
#    define _PAPPL_DEBUG(...)

#    define _papplMutexDestroy(obj,which) pthread_mutex_destroy(&obj->which)
#    define _papplMutexInit(obj,which) pthread_mutex_init(&obj->which, NULL)
#    define _papplMutexLock(obj,which) pthread_mutex_lock(&obj->which)
#    define _papplMutexUnlock(obj,which) pthread_mutex_unlock(&obj->which)

#    define _papplRWLockDestroy(obj) pthread_rwlock_destroy(&obj->rwlock)
#    define _papplRWLockInit(obj) pthread_rwlock_init(&obj->rwlock, NULL)
#    define _papplRWLockRead(obj) pthread_rwlock_rdlock(&obj->rwlock)
#    define _papplRWLockWrite(obj) pthread_rwlock_wrlock(&obj->rwlock)
#    define _papplRWUnlock(obj) pthread_rwlock_unlock(&obj->rwlock)

#    define _papplRWLockDestroyN(obj,which) pthread_rwlock_destroy(&obj->which)
#    define _papplRWLockInitN(obj,which) pthread_rwlock_init(&obj->which, NULL)
#    define _papplRWLockReadN(obj,which) pthread_rwlock_rdlock(&obj->which)
#    define _papplRWLockWriteN(obj,which) pthread_rwlock_wrlock(&obj->which)
#    define _papplRWUnlockN(obj,which) pthread_rwlock_unlock(&obj->which)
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

typedef struct _pappl_ipp_filter_s	// Attribute filter
{
  cups_array_t		*ra;			// Requested attributes
  ipp_tag_t		group_tag;		// Group to copy
  int			quickcopy;		// Quick copy attributes?
} _pappl_ipp_filter_t;

typedef struct _pappl_link_s		// Web interface navigation link
{
  char			*label,			// Label
			*path_or_url;		// Path or URL
  pappl_loptions_t	options;		// Link options
} _pappl_link_t;


//
// Utility functions...
//

extern ipp_t		*_papplContactExport(pappl_contact_t *contact) _PAPPL_PRIVATE;
extern void		_papplContactImport(ipp_t *col, pappl_contact_t *contact) _PAPPL_PRIVATE;
extern void		_papplCopyAttributes(ipp_t *to, ipp_t *from, cups_array_t *ra, ipp_tag_t group_tag, int quickcopy) _PAPPL_PRIVATE;
extern bool		_papplIsEqual(const char *a, const char *b) _PAPPL_PRIVATE;
extern const char	*_papplLookupString(unsigned bit, size_t num_strings, const char * const *strings) _PAPPL_PRIVATE;
extern size_t		_papplLookupStrings(unsigned value, size_t max_keywords, char *keywords[], size_t num_strings, const char * const *strings) _PAPPL_PRIVATE;
extern unsigned		_papplLookupValue(const char *keyword, size_t num_strings, const char * const *strings) _PAPPL_PRIVATE;


#endif // !_PAPPL_BASE_PRIVATE_H_

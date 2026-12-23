//
// Utility to parse the PAPPL mutex/rwlock logs.
//
// Usage:
//
//   ./parse-lock-log FILENAME.log
//
// Copyright © 2022-2026 by Michael R Sweet
//
// Licensed under Apache License v2.0.  See the file "LICENSE" for more
// information.
//

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>


//
// Limits...
//

#define MAX_THREADS	1000
#define MAX_OBJS	10000


//
// Types/structures...
//

typedef unsigned long long log_addr_t;	// Thread/object address

typedef struct log_obj_s		// Object information
{
  log_addr_t		address;	// Object address
  char			name[256];	// Object name
  int			initialized;	// Was the lock initialized?

  int			num_mx_threads;	// Number of mutex threads, if any
  log_addr_t		mx_threads[MAX_THREADS];
					// Mutex threads
  char			mx_functions[MAX_THREADS][32];
					// Mutex functions
  long			mx_lines[MAX_THREADS];

  int			num_rd_threads;	// Number of reader threads, if any
  log_addr_t		rd_threads[MAX_THREADS];
					// Reader threads
  char			rd_functions[MAX_THREADS][32];
  long			rd_lines[MAX_THREADS];

  int			num_wr_threads;	// Number of writer threads, if any
  log_addr_t		wr_threads[MAX_THREADS];
					// Writer threads
  char			wr_functions[MAX_THREADS][32];
					// Writer functions
  long			wr_lines[MAX_THREADS];
} log_obj_t;


//
// 'main()' - Main entry.
//

int					// O - Exit status
main(int  argc,				// I - Number of command-line arguments
     char *argv[])			// I - Command-line arguments
{
  FILE		*fp;			// Log file
  char		line[1024],		// Line
		*ptr;			// Pointer into line
  log_addr_t	thread;			// Thread
  char		*function;		// Function name
  long		linenum;		// Line number
  char		action;			// First character of action ("rdlock", "wrlock", "unlock")
  log_addr_t	obj;			// Object
  char		*objname;		// Object name
  int		i, j, k;		// Looping vars
  int		num_objs = 0;		// Number of objects
  log_obj_t	*objs,			// Objects
		*curobj;		// Current object
  int		errors = 0;		// Number of errors
  const char	*filename = NULL;	// File to parse
  bool		show_blocking = false;	// Show blocking objects?


  // Check command-line...
  for (i = 1; i < argc; i ++)
  {
    if (!strcmp(argv[i], "--help"))
    {
      puts("Usage: parse-lock-log [--show-blocking] FILENAME.log");
      return (0);
    }
    else if (!strcmp(argv[i], "--show-blocking"))
    {
      show_blocking = true;
    }
    else if (!strncmp(argv[i], "--", 2) || filename)
    {
      fprintf(stderr, "parse-lock-log: Unknown option '%s'.\n", argv[i]);
      return (1);
    }
    else
    {
      filename = argv[i];
    }
  }

  if (!filename)
  {
    fputs("parse-lock-log: No log filename specified.\n", stderr);
    return (1);
  }

  if ((fp = fopen(filename, "r")) == NULL)
  {
    fprintf(stderr, "parse-lock-log: Unable to open '%s': %s\n", filename, strerror(errno));
    return (1);
  }

  if ((objs = calloc(MAX_OBJS, sizeof(log_obj_t))) == NULL)
  {
    perror("parse-lock-log: Unable to allocate objects");
    return (1);
  }

  // Scan log...
  while (fgets(line, sizeof(line), fp))
  {
    // Parse log line of the following format:
    //
    //   THREAD/FUNCTION:LINE-NUMBER: ACTION OBJ(OBJNAME)
    if (strncmp(line, "0x", 2))
    {
      if ((ptr = strstr(line, " 0x")) == NULL)
        continue;

      thread = strtoull(ptr, &ptr, 16);
    }
    else
    {
      thread = strtoull(line, &ptr, 16);
    }

    if (!ptr || *ptr != '/' || !ptr[1])
      continue;

    function = ptr + 1;
    if ((ptr = strchr(function, ':')) == NULL)
      continue;
    *ptr++ = '\0';

    if ((linenum = strtol(ptr, &ptr, 10)) <= 0 || !ptr || *ptr != ':')
      continue;

    ptr ++;
    while (*ptr && isspace(*ptr))
      ptr ++;

    if (strncmp(ptr, "destroy ", 8) && strncmp(ptr, "init ", 5) && strncmp(ptr, "lock ", 5) && strncmp(ptr, "rdlock ", 7) && strncmp(ptr, "unlock ", 7) && strncmp(ptr, "wrlock ", 7))
      continue;
    action = *ptr;

    if ((ptr = strchr(ptr, ' ')) == NULL)
      continue;

    obj = strtoull(ptr, &ptr, 16);
    if (!ptr || *ptr != '(')
      continue;

    objname = ptr + 1;
    if ((ptr = strchr(objname, ')')) == NULL)
      continue;
    *ptr = '\0';

    // Find the object...
    for (i = 0, curobj = objs; i < num_objs; i ++, curobj ++)
    {
      if (curobj->address == obj)
        break;
    }

    if (i >= num_objs)
    {
      // New object...
      num_objs ++;
      if (num_objs > MAX_OBJS)
      {
        fprintf(stderr, "ERROR: Reached limit of %d objects.\n", MAX_OBJS);
        return (1);
      }

      memset(curobj, 0, sizeof(log_obj_t));
      strncpy(curobj->name, objname, sizeof(curobj->name) - 1);
      curobj->address = obj;
    }

    // Now process the rdlock, unlock, or wrlock action...
    if (action == 'd')
    {
      // destroy
      if (curobj->initialized <= 0)
      {
	printf("%llx/%s:%ld trying to destroy a lock (%s) that isn't initialized.\n", thread, function, linenum, curobj->name);
	errors ++;
      }

      curobj->initialized = 0;
    }
    else if (action == 'i')
    {
      // init
      if (curobj->initialized > 0)
      {
	printf("%llx/%s:%ld trying to initialize a lock (%s) that was already initialized (%s).\n", thread, function, linenum, objname, curobj->name);
	errors ++;
      }

      curobj->initialized = 1;
      strncpy(curobj->name, objname, sizeof(curobj->name) - 1);
    }
    else if (action == 'l')
    {
      // lock
      if (curobj->initialized == 0)
      {
	printf("%llx/%s:%ld trying to get a lock (%s) that isn't initialized.\n", thread, function, linenum, curobj->name);
	curobj->initialized = -1;
        errors ++;
      }

      if (curobj->num_mx_threads)
      {
        // Report on active mutexes...
        for (i = 0; i < curobj->num_mx_threads; i ++)
        {
          if (curobj->mx_threads[i] == thread)
          {
            printf("%llx/%s:%ld trying to get a lock (%s) while holding a lock (%s).\n", thread, function, linenum, curobj->name, curobj->wr_functions[i]);
            errors ++;
            break;
          }
        }

        if (show_blocking && i >= curobj->num_mx_threads)
        {
	  printf("BLOCKING: %llx/%s:%ld trying to get a lock (%s) while lock held by", thread, function, linenum, curobj->name);
	  for (i = 0; i < curobj->num_mx_threads; i ++)
	    printf(" %llx/%s:%ld", curobj->mx_threads[i], curobj->mx_functions[i], curobj->mx_lines[i]);
	  putchar('\n');
	}
      }

      // Add read lock...
      if (curobj->num_mx_threads >= MAX_THREADS)
      {
	fprintf(stderr, "ERROR: Reached limit of %d threads.\n", MAX_THREADS);
	return (1);
      }

      curobj->mx_threads[curobj->num_mx_threads] = thread;
      strncpy(curobj->mx_functions[curobj->num_mx_threads], function, sizeof(curobj->mx_functions[0]) - 1);
      curobj->mx_lines[curobj->num_mx_threads] = linenum;
      curobj->num_mx_threads ++;
    }
    else if (action == 'r')
    {
      // rdlock
      if (curobj->initialized == 0)
      {
	printf("%llx/%s:%ld trying to get a read lock (%s) that isn't initialized.\n", thread, function, linenum, curobj->name);
	curobj->initialized = -1;
        errors ++;
      }

      if (curobj->num_wr_threads)
      {
        // Report on active writer locks...
        for (i = 0; i < curobj->num_wr_threads; i ++)
        {
          if (curobj->wr_threads[i] == thread)
          {
            printf("%llx/%s:%ld trying to get a read lock (%s) while holding a write lock (%s:%ld).\n", thread, function, linenum, curobj->name, curobj->wr_functions[i], curobj->wr_lines[i]);
            errors ++;
            break;
          }
        }

        if (show_blocking && i >= curobj->num_wr_threads)
        {
	  printf("BLOCKING: %llx/%s:%ld trying to get a read lock (%s) while write lock held by", thread, function, linenum, curobj->name);
	  for (i = 0; i < curobj->num_wr_threads; i ++)
	    printf(" %llx/%s:%ld", curobj->wr_threads[i], curobj->wr_functions[i], curobj->wr_lines[i]);
	  putchar('\n');
	}
      }

      // Check for extra read locks...
      for (i = 0; i < curobj->num_rd_threads; i ++)
      {
        if (curobj->rd_threads[i] == thread)
        {
	  printf("%llx/%s:%ld trying to get a read lock (%s) while holding a read lock.\n", thread, function, linenum, curobj->name);
	  errors ++;
	  continue;
	}
      }

      // Add read lock...
      if (curobj->num_rd_threads >= MAX_THREADS)
      {
	fprintf(stderr, "ERROR: Reached limit of %d threads.\n", MAX_THREADS);
	return (1);
      }

      curobj->rd_threads[curobj->num_rd_threads] = thread;
      strncpy(curobj->rd_functions[curobj->num_rd_threads], function, sizeof(curobj->rd_functions[0]) - 1);
      curobj->rd_lines[curobj->num_rd_threads] = linenum;
      curobj->num_rd_threads ++;
    }
    else if (action == 'u')
    {
      // unlock
      if (curobj->initialized == 0)
      {
	printf("%llx/%s:%ld trying to unlock a lock (%s) that isn't initialized.\n", thread, function, linenum, curobj->name);
	curobj->initialized = -1;
        errors ++;
      }

      if (curobj->num_mx_threads == 0 && curobj->num_rd_threads == 0 && curobj->num_wr_threads == 0)
      {
        printf("%llx/%s:%ld trying to unlock (%s) but there are no locks.\n", thread, function, linenum, curobj->name);
        errors ++;
        continue;
      }

      for (i = 0; i < curobj->num_mx_threads; i ++)
      {
        if (curobj->mx_threads[i] == thread)
          break;
      }

      for (j = 0; j < curobj->num_rd_threads; j ++)
      {
        if (curobj->rd_threads[j] == thread)
          break;
      }

      for (k = 0; k < curobj->num_wr_threads; k ++)
      {
        if (curobj->wr_threads[k] == thread)
          break;
      }

      if (i >= curobj->num_mx_threads && j >= curobj->num_rd_threads && k >= curobj->num_wr_threads)
      {
        printf("%llx/%s:%ld trying to unlock (%s) but does not hold a lock.\n", thread, function, linenum, curobj->name);
        errors ++;
        continue;
      }

      if (i < curobj->num_mx_threads)
      {
        // Remove thread from mutex locks
        curobj->num_mx_threads --;
        if (i < curobj->num_mx_threads)
        {
          memmove(curobj->mx_threads + i, curobj->mx_threads + i + 1, (size_t)(curobj->num_mx_threads - i) * sizeof(log_addr_t));
          memmove(curobj->mx_functions[i], curobj->mx_functions[i + 1], (size_t)(curobj->num_mx_threads - i) * sizeof(curobj->mx_functions[0]));
          memmove(curobj->mx_lines + i, curobj->mx_lines + i + 1, (size_t)(curobj->num_mx_threads - i) * sizeof(long));
        }
      }

      if (j < curobj->num_rd_threads)
      {
        // Remove thread from read locks
        curobj->num_rd_threads --;
        if (j < curobj->num_rd_threads)
        {
          memmove(curobj->rd_threads + j, curobj->rd_threads + j + 1, (size_t)(curobj->num_rd_threads - j) * sizeof(log_addr_t));
          memmove(curobj->rd_functions[j], curobj->rd_functions[j + 1], (size_t)(curobj->num_rd_threads - j) * sizeof(curobj->rd_functions[0]));
          memmove(curobj->rd_lines + j, curobj->rd_lines + j + 1, (size_t)(curobj->num_rd_threads - j) * sizeof(long));
        }
      }

      if (k < curobj->num_wr_threads)
      {
        // Remove thread from write locks
        curobj->num_wr_threads --;
        if (k < curobj->num_wr_threads)
        {
          memmove(curobj->wr_threads + k, curobj->wr_threads + k + 1, (size_t)(curobj->num_wr_threads - k) * sizeof(log_addr_t));
          memmove(curobj->wr_functions[k], curobj->wr_functions[k + 1], (size_t)(curobj->num_wr_threads - k) * sizeof(curobj->wr_functions[0]));
          memmove(curobj->wr_lines + k, curobj->wr_lines + k + 1, (size_t)(curobj->num_wr_threads - k) * sizeof(long));
        }
      }
    }
    else
    {
      // wrlock
      if (curobj->initialized == 0)
      {
	printf("%llx/%s:%ld trying to get a write lock (%s) that isn't initialized.\n", thread, function, linenum, curobj->name);
	curobj->initialized = -1;
	errors ++;
      }

      for (i = 0; i < curobj->num_rd_threads; i ++)
      {
        if (curobj->rd_threads[i] == thread)
        {
          printf("%llx/%s:%ld trying to get a write lock (%s) while holding a read lock (%s:%ld).\n", thread, function, linenum, curobj->name, curobj->rd_functions[i], curobj->rd_lines[i]);
          errors ++;
          break;
        }
      }

      if (show_blocking && i >= curobj->num_rd_threads && i)
      {
	printf("BLOCKING: %llx/%s:%ld trying to get a write lock (%s) while read lock held by", thread, function, linenum, curobj->name);
	for (i = 0; i < curobj->num_rd_threads; i ++)
	  printf(" %llx/%s:%ld", curobj->rd_threads[i], curobj->rd_functions[i], curobj->rd_lines[i]);
	putchar('\n');
      }

      for (i = 0; i < curobj->num_wr_threads; i ++)
      {
        if (curobj->wr_threads[i] == thread)
        {
          printf("%llx/%s:%ld trying to get a write lock (%s) while holding a write lock.\n", thread, function, linenum, curobj->name);
          errors ++;
          continue;
        }
      }

      if (show_blocking && i >= curobj->num_wr_threads && i)
      {
	printf("BLOCKING: %llx/%s:%ld trying to get a write lock (%s) while write lock held by", thread, function, linenum, curobj->name);
	for (i = 0; i < curobj->num_wr_threads; i ++)
	  printf(" %llx/%s:%ld", curobj->wr_threads[i], curobj->wr_functions[i], curobj->wr_lines[i]);
	putchar('\n');
      }

      // Add write lock...
      if (curobj->num_wr_threads >= MAX_THREADS)
      {
	fprintf(stderr, "ERROR: Reached limit of %d threads.\n", MAX_THREADS);
	return (1);
      }

      curobj->wr_threads[curobj->num_wr_threads] = thread;
      strncpy(curobj->wr_functions[curobj->num_wr_threads], function, sizeof(curobj->wr_functions[0]) - 1);
      curobj->wr_lines[curobj->num_wr_threads] = linenum;
      curobj->num_wr_threads ++;
    }
  }

  // Check objects...
  puts("\nSummary:\n");
  printf("  %d object(s) with %d error(s) in run\n", num_objs, errors);

  for (i = num_objs, curobj = objs; i > 0; i --, curobj ++)
  {
    if (curobj->initialized > 0)
      printf("  %llx(%s) was never destroyed.\n", curobj->address, curobj->name);
    else if (curobj->initialized < 0)
      printf("  %llx(%s) was never initialized.\n", curobj->address, curobj->name);

    if (curobj->num_mx_threads)
    {
      printf("  %llx(%s) still has %d lock(s):", curobj->address, curobj->name, curobj->num_mx_threads);
      for (j = 0; j < curobj->num_mx_threads; j ++)
        printf(" %llx/%s:%ld", curobj->mx_threads[j], curobj->mx_functions[j], curobj->mx_lines[j]);
      putchar('\n');
    }

    if (curobj->num_rd_threads)
    {
      printf("  %llx(%s) still has %d read lock(s):", curobj->address, curobj->name, curobj->num_rd_threads);
      for (j = 0; j < curobj->num_rd_threads; j ++)
        printf(" %llx/%s:%ld", curobj->rd_threads[j], curobj->rd_functions[j], curobj->rd_lines[j]);
      putchar('\n');
    }

    if (curobj->num_wr_threads)
    {
      printf("  %llx(%s) still has %d write lock(s):", curobj->address, curobj->name, curobj->num_wr_threads);
      for (j = 0; j < curobj->num_wr_threads; j ++)
        printf(" %llx/%s:%ld", curobj->wr_threads[j], curobj->wr_functions[j], curobj->wr_lines[j]);
      putchar('\n');
    }
  }

  // Clean up and return...
  fclose(fp);

  return (0);
}

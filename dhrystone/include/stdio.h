#ifndef _DHRY_STDIO_H_
#define _DHRY_STDIO_H_

#include <connsys/runtime.h>

typedef struct _dhry_file FILE;
extern FILE *stdout;

int fflush(FILE *stream);
int scanf(const char *fmt, ...);

#endif

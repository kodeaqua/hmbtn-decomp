#ifndef CLIB_H
#define CLIB_H

/* C library string functions that the SDK headers do not declare. */

#ifdef VBTN_NATIVE
#include <string.h>
#else
char *strcat(char *dst, const char *src);
char *strcpy(char *dst, const char *src);
#endif

#endif /* CLIB_H */

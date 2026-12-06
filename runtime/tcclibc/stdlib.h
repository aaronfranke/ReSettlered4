#ifndef S2R_STDLIB_H
#define S2R_STDLIB_H
#include <stddef.h>
void *malloc(size_t);
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
void free(void *);
void qsort(void *, size_t, size_t, int (*)(const void *, const void *));
int abs(int);
int atoi(const char *);
long strtol(const char *, char **, int);
#endif

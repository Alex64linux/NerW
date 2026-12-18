#define _GNU_SOURCE
#include <stdio.h>
#include <stddef.h>
extern void *__libc_malloc(size_t); extern void *__libc_calloc(size_t,size_t);
extern void *__libc_realloc(void*,size_t); extern void __libc_free(void*);
static unsigned long m, c, r, f;
void *malloc(size_t n){ m++; return __libc_malloc(n); }
void *calloc(size_t a,size_t b){ c++; return __libc_calloc(a,b); }
void *realloc(void*p,size_t n){ r++; return __libc_realloc(p,n); }
void free(void*p){ if(p) f++; __libc_free(p); }
__attribute__((destructor)) static void rep(void){
  fprintf(stderr,"malloc=%lu calloc=%lu realloc=%lu free=%lu\n",m,c,r,f); }

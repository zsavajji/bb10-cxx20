/* BB10's <pthread.h>, plus pthread_getattr_np() as on Linux, for the stack
 * of a running thread (libbb10-cxx20-rt.a, src-rt/qnx.c). */
#include_next <pthread.h>

#ifndef BB10_CXX20_PTHREAD_H
#define BB10_CXX20_PTHREAD_H
#ifdef __cplusplus
extern "C" {
#endif
/* Sets the stack of the thread in *__attr, which it initialises (destroy it
 * with pthread_attr_destroy()): pthread_attr_getstack() then gives the lowest
 * address and the size, guard page included. The other attributes are the
 * defaults, not the thread's. */
int pthread_getattr_np(pthread_t __thr, pthread_attr_t *__attr);
#ifdef __cplusplus
}
#endif
#endif

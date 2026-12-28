/* bb10_getspecific(): pthread_getspecific() without the two calls into libc
 * it costs on BB10, for code that reads a thread's data very often (an
 * allocator's per-thread cache, say). It does what libc's does: QNX keeps the
 * running thread's storage block in the kernel's page for this processor,
 * and a thread has room only for the keys up to the highest one it has set.
 * (The method of this toolchain's thread_local, src-rt/emutls.c.) */
#ifndef BB10_CXX20_BB10_PTHREAD_H
#define BB10_CXX20_BB10_PTHREAD_H
#include <pthread.h>
#include <sys/storage.h>
#include <sys/syspage.h>

static inline void *bb10_getspecific(pthread_key_t __key)
{
    struct _thread_local_storage *__storage = _cpupage_ptr->tls;
    return (unsigned)__key < __storage->__numkeys ? __storage->__keydata[__key] : (void *)0;
}
#endif

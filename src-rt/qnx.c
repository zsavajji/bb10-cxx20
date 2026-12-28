/* What programs ported from Linux expect of the platform and BB10 (QNX 6.6)
 * provides another way: __clear_cache(), getauxval() and
 * pthread_getattr_np(). Declared by the wrappers in include/bb10-compat/
 * (__clear_cache() by the compiler: __builtin___clear_cache). */
#include <devctl.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/procfs.h>
#include <sys/syspage.h>
#include <unistd.h>

/* Makes newly written code visible to the processor: what a JIT calls after
 * it writes. compiler-rt's version, in the image's builtins, aborts (it
 * knows no QNX). Without MS_SYNC, which would go through the process manager
 * for memory that has no file behind it, and takes ten times as long. */
void __clear_cache(void *start, void *end)
{
    msync(start, (size_t)((char *)end - (char *)start), MS_INVALIDATE_ICACHE);
}

unsigned long getauxval(unsigned long type)
{
    if (type == AT_HWCAP) {
        unsigned flags = SYSPAGE_ENTRY(cpuinfo)->flags;
        unsigned long hwcap = 0;
        if (flags & ARM_CPU_FLAG_V7) /* what every ARMv7-A processor has */
            hwcap |= HWCAP_HALF | HWCAP_THUMB | HWCAP_FAST_MULT | HWCAP_EDSP;
        if (flags & ARM_CPU_FLAG_NEON) /* which comes with VFPv3 */
            hwcap |= HWCAP_NEON | HWCAP_VFP | HWCAP_VFPv3;
        if (flags & ARM_CPU_FLAG_IDIV)
            hwcap |= HWCAP_IDIV;
        if (flags & ARM_CPU_FLAG_VFP_D32)
            hwcap |= HWCAP_VFPD32;
        return hwcap;
    }
    if (type == AT_HWCAP2)
        return 0;
    errno = ENOENT;
    return 0;
}

/* libc's thread storage has the stack's address but not its size
 * (__reserved1, where QNX 6.5 had __stacksize): the process manager says. */
int pthread_getattr_np(pthread_t thread, pthread_attr_t *attr)
{
    procfs_status status;
    int fd = open("/proc/self/as", O_RDONLY);
    if (fd == -1 && (fd = open("/proc/self", O_RDONLY)) == -1)
        return errno;
    status.tid = thread;
    int error = devctl(fd, DCMD_PROC_TIDSTATUS, &status, sizeof status, NULL);
    close(fd);
    if (error)
        return error;
    /* For a thread that is gone it answers with the next one. */
    if (status.tid != thread)
        return ESRCH;
    pthread_attr_init(attr);
    attr->__stackaddr = (void *)(uintptr_t)status.stkbase;
    attr->__stacksize = status.stksize;
    return 0;
}

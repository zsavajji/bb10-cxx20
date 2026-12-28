/* BB10's <sys/auxv.h>, plus getauxval() for AT_HWCAP with Linux's ARM bits,
 * answered from the kernel's system page (libbb10-cxx20-rt.a,
 * src-rt/qnx.c). Libraries that otherwise find NEON by running an
 * instruction and catching SIGILL must not do that here: a BB10 thread that
 * caught a SIGILL cannot use the FPU afterwards. */
#include_next <sys/auxv.h>

#ifndef BB10_CXX20_SYS_AUXV_H
#define BB10_CXX20_SYS_AUXV_H
#define AT_HWCAP  16
#define AT_HWCAP2 26 /* ARMv8's bits: always 0 */
#define HWCAP_HALF      (1 << 1)
#define HWCAP_THUMB     (1 << 2)
#define HWCAP_FAST_MULT (1 << 4)
#define HWCAP_VFP       (1 << 6)
#define HWCAP_EDSP      (1 << 7)
#define HWCAP_NEON      (1 << 12)
#define HWCAP_VFPv3     (1 << 13)
#define HWCAP_IDIVA     (1 << 17)
#define HWCAP_IDIVT     (1 << 18)
#define HWCAP_VFPD32    (1 << 19)
#define HWCAP_IDIV      (HWCAP_IDIVA | HWCAP_IDIVT)
#ifdef __cplusplus
extern "C" {
#endif
/* Any other type: 0, and errno is ENOENT. */
unsigned long getauxval(unsigned long __type);
#ifdef __cplusplus
}
#endif
#endif

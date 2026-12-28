/* BB10's <math.h>, outside its own C++ branch (which libc++ replaces),
 * defines cos(), sin(), log() and their variants as macros over internal
 * helpers. The real functions are declared too; libc++ declares its
 * overloads under these names, so the macros go in C++.
 *
 * Its <xtgmath.h> also declares templates for mixed argument types, such as
 * fmod(double, int), which make those calls ambiguous next to libc++'s own;
 * _HAS_GENERIC_TEMPLATES 0 is the SDK's switch for leaving them out. */
#if defined(__cplusplus) && !defined(_HAS_GENERIC_TEMPLATES)
# define _HAS_GENERIC_TEMPLATES	0
#endif

/* The SDK's <math.h> pushes the structure packing (<_pack64.h>) and never
 * pops it. Harmless to layouts, since what it pushes is the default, but a
 * program's own #pragma pack(pop) would then take this entry, not its own. */
#ifndef _MATH
# include_next <math.h>
# include <_packpop.h>
#else
# include_next <math.h>
#endif

#if defined(__cplusplus)
# undef cos
# undef cosf
# undef cosl
# undef cosh
# undef coshf
# undef coshl
# undef log
# undef logf
# undef logl
# undef log10
# undef log10f
# undef log10l
# undef log2
# undef log2f
# undef log2l
# undef sin
# undef sinf
# undef sinl
# undef sinh
# undef sinhf
# undef sinhl
#endif

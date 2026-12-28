/* A program's #pragma pack(push) and (pop) around its first <math.h>, which
 * in the SDK pushes the packing itself and never pops: the program's pop
 * must take the program's entry. */
#pragma pack(push, 1)
#include <math.h>
#pragma pack(pop)
struct __attribute__((aligned(16))) aligned16 { char c; };
struct after_pop { char a; struct aligned16 s; };
_Static_assert(__builtin_offsetof(struct after_pop, s) == 16, "#pragma pack(pop) took <math.h>'s entry");

/* The SDK's C and POSIX headers, each included twice (directly and through
 * others), to check that they compile and are guarded in C and in C++. */
#include <assert.h>
#include <ctype.h>
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <inttypes.h>
#include <libintl.h>
#include <limits.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <syslog.h>
#include <time.h>
#include <uchar.h>
#include <wchar.h>
#include <wctype.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <ftw.h>
#include <glob.h>
#include <link.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <semaphore.h>
#include <spawn.h>
#include <sys/auxv.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/siginfo.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syslog.h>
#include <sys/time.h>
#include <sys/timeb.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#include <bb10-cxx20/pthread.h>
/* Again, for the include guards. */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <locale.h>
#include <malloc.h>
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/siginfo.h>
#include <sys/stat.h>
#include <sys/timeb.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>

/* None of them leaves the structure packing changed (the SDK's <math.h> did,
 * to 8, for a compiler without __PRAGMA_PACK_PUSH_POP__), and its
 * <_pack64.h> regions keep a member's own alignment. */
#ifndef BB10_CXX20_TESTS_PACKING
#define BB10_CXX20_TESTS_PACKING
struct __attribute__((aligned(16))) bb10_aligned16 { char c; };
struct bb10_after_headers { char a; struct bb10_aligned16 s; };
#include <_pack64.h>
struct bb10_in_pack64 { char a; struct bb10_aligned16 s; };
#include <_packpop.h>
_Static_assert(__builtin_offsetof(struct bb10_after_headers, s) == 16, "an SDK header left the packing at 8");
_Static_assert(__builtin_offsetof(struct bb10_in_pack64, s) == 16, "<_pack64.h> packs to 8");
#endif

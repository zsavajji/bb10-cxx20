#include "sdk-headers.h"

/* <uchar.h>'s types, and <syslog.h>'s and <sys/auxv.h>'s declarations. */
char16_t utf16 = u'q';
char32_t utf32 = U'q';
unsigned long (*auxval)(unsigned long) = getauxval;
void (*logger)(int, const char *, ...) = syslog;
int priority = LOG_MAKEPRI(LOG_USER, LOG_DEBUG) | LOG_UPTO(LOG_ERR) | AT_HWCAP | HWCAP_NEON;

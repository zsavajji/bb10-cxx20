/* BB10's <libintl.h> (GNU gettext's) defines printf, fprintf, snprintf and
 * the rest of the family as macros for libintl_printf() and so on, which add
 * numbered arguments (%1$s). In C++ the macros also rename every member
 * function and std:: name spelled the same (std::printf, a stream class's
 * printf()), so they go there; C keeps them. C++ code that needs numbered
 * arguments can call libintl_printf() by name. */
#include_next <libintl.h>

#ifdef __cplusplus
# undef fprintf
# undef vfprintf
# undef printf
# undef vprintf
# undef sprintf
# undef vsprintf
# undef snprintf
# undef vsnprintf
# undef asprintf
# undef vasprintf
# undef fwprintf
# undef vfwprintf
# undef wprintf
# undef vwprintf
# undef swprintf
# undef vswprintf
#endif

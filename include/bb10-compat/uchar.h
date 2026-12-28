/* C11's <uchar.h>, which the BB10 SDK lacks: the types only (in C++ they are
 * keywords). BB10's libc has none of mbrtoc16(), c16rtomb(), mbrtoc32() and
 * c32rtomb(), so they are not declared. */
#ifndef BB10_CXX20_UCHAR_H
#define BB10_CXX20_UCHAR_H
#include <stddef.h>
#include <wchar.h>
#if !defined(__cplusplus) || __cplusplus < 201103L
typedef __CHAR16_TYPE__ char16_t;
typedef __CHAR32_TYPE__ char32_t;
#endif
#endif

/* __clear_cache(), as a JIT uses it: code written to memory runs, in ARM and
 * in Thumb mode, and after it is rewritten in place the new code runs, not
 * what the processor's instruction cache held. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

typedef int (*function)(void);

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0); /* a crash keeps what was printed */
    size_t length = 4096;
    char *code = mmap(NULL, length, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (code == MAP_FAILED) {
        perror("mmap, writable and executable");
        return 1;
    }
    int failures = 0, stale = 0;
    for (int thumb = 0; thumb < 2; ++thumb) {
        int wrong = 0;
        for (int i = 0; i < 20000; ++i) {
            int value = i & 0xff;
            if (thumb) {
                uint16_t words[] = { (uint16_t)(0x2000 | value), 0x4770 }; /* movs r0, #value; bx lr */
                memcpy(code, words, sizeof words);
            } else {
                uint32_t words[] = { 0xe3a00000u | (uint32_t)value, 0xe12fff1eu }; /* mov r0, #value; bx lr */
                memcpy(code, words, sizeof words);
            }
            __builtin___clear_cache(code, code + 8);
            if (((function)(uintptr_t)(code + thumb))() != value)
                ++wrong;
        }
        printf("%-28s %s\n", thumb ? "__clear_cache, Thumb code" : "__clear_cache, ARM code", wrong ? "FAIL" : "ok");
        failures += wrong != 0;
        /* For comparison only: the same without the call. */
        for (int i = 0; i < 20000; ++i) {
            code[0] = (char)i;
            if (((function)(uintptr_t)(code + thumb))() != (i & 0xff))
                ++stale;
        }
    }
    printf("without it, old code ran %d times in 40000\n", stale);
    printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

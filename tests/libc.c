/* The functions libbb10-cxx20-rt.a adds to BB10's libc. */
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <syslog.h>
#include <unistd.h>
#include <wchar.h>
#include <bb10-cxx20/pthread.h>

static int failures;

static void check(const char *name, int ok)
{
    printf("%-28s %s\n", name, ok ? "ok" : "FAIL");
    if (!ok)
        ++failures;
}

/* The address of a local variable is inside the stack pthread_getattr_np() reports. */
static void *on_own_stack(void *unused)
{
    char local;
    pthread_attr_t attr;
    void *lowest = NULL;
    size_t size = 0;
    (void)unused;
    if (pthread_getattr_np(pthread_self(), &attr) != 0)
        return NULL;
    pthread_attr_getstack(&attr, &lowest, &size);
    pthread_attr_destroy(&attr);
    return &local >= (char *)lowest && &local < (char *)lowest + size ? &failures : NULL;
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0); /* a crash keeps what was printed */
    const char text[] = "BlackBerry 10 on QNX";
    check("memmem", memmem(text, sizeof text - 1, "10", 2) == text + 11 && !memmem(text, 4, "Berry", 5));
    check("memrchr", memrchr(text, 'B', sizeof text - 1) == text + 5);
    check("strchrnul", *strchrnul(text, 'z') == '\0' && strchrnul(text, 'Q') == text + 17);

    char *buffer = NULL;
    check("asprintf", asprintf(&buffer, "%s %d", "OS", 10) == 5 && !strcmp(buffer, "OS 10"));
    free(buffer);
    void *block = malloc(100);
    check("malloc_usable_size", malloc_usable_size(block) >= 100 && malloc_usable_size(NULL) == 0);
    free(block);
    void *aligned = aligned_alloc(4096, 4096);
    check("aligned_alloc", aligned && ((size_t)aligned & 4095) == 0);
    free(aligned);

    /* A multibyte character cut by the byte limit stays in the state, and the
     * next call finishes it. Only where the locale's encoding is UTF-8. */
    const char utf8[] = "a\xc3\xa9z";
    const char *next = utf8;
    wchar_t wide[4], probed;
    mbstate_t state;
    memset(&state, 0, sizeof state);
    if (mbrtowc(&probed, utf8 + 1, 2, &state) == 2) {
        memset(&state, 0, sizeof state);
        size_t head = mbsnrtowcs(wide, &next, 2, 4, &state);
        size_t tail = head == 1 ? mbsnrtowcs(wide + 1, &next, (size_t)(utf8 + 4 - next), 3, &state) : 0;
        check("mbsnrtowcs, split character", head == 1 && tail == 2 && next == utf8 + 4
                && wide[0] == L'a' && wide[1] == 0xe9 && wide[2] == L'z');
    } else {
        printf("%-28s skipped (not UTF-8)\n", "mbsnrtowcs");
    }

    const char *tmpdir = getenv("TMPDIR");
    char template[512];
    snprintf(template, sizeof template, "%s/bb10-cxx20-XXXXXX", tmpdir ? tmpdir : "/tmp");
    int fd = mkostemp(template, O_CLOEXEC);
    check("mkostemp", fd != -1 && (fcntl(fd, F_GETFD) & FD_CLOEXEC));
    FILE *file = fd != -1 ? fdopen(fd, "w+") : NULL;
    char *line = NULL;
    size_t size = 0;
    ssize_t first = -1, second = -1, end = 0;
    if (file) {
        fputs("first line\nsecond", file);
        rewind(file);
        first = getline(&line, &size, file);
        int ok = first == 11 && !strcmp(line, "first line\n");
        second = getline(&line, &size, file);
        ok = ok && second == 6 && !strcmp(line, "second");
        end = getline(&line, &size, file);
        check("getline", ok && end == -1);
        fclose(file);
        unlink(template);
    } else {
        check("getline", 0);
    }
    free(line);

    int fds[2];
    check("pipe2", pipe2(fds, O_CLOEXEC | O_NONBLOCK) == 0 && (fcntl(fds[0], F_GETFD) & FD_CLOEXEC)
            && (fcntl(fds[1], F_GETFL) & O_NONBLOCK));
    int copy = dup3(fds[0], 100, O_CLOEXEC);
    check("dup3", copy == 100 && (fcntl(copy, F_GETFD) & FD_CLOEXEC) && dup3(5, 5, 0) == -1 && errno == EINVAL);
    close(copy);
    close(fds[0]);
    close(fds[1]);

    size_t length = 1 << 16;
    void *pages = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    check("madvise", pages != MAP_FAILED && madvise(pages, length, MADV_WILLNEED) == 0);
    /* MADV_DONTNEED does nothing: the contents stay. */
    memset(pages, 0x5a, length);
    check("madvise DONTNEED", madvise(pages, length, MADV_DONTNEED) == 0
            && ((unsigned char *)pages)[length - 1] == 0x5a);
    munmap(pages, length);

    /* The driver compiles for NEON, so every phone has to report it. */
    check("getauxval", (getauxval(AT_HWCAP) & HWCAP_NEON) && getauxval(AT_HWCAP2) == 0);

    pthread_t thread;
    void *inside = NULL;
    check("pthread_getattr_np", on_own_stack(NULL) != NULL);
    check("pthread_getattr_np, a thread", pthread_create(&thread, NULL, on_own_stack, NULL) == 0
            && pthread_join(thread, &inside) == 0 && inside != NULL);

    /* A key this thread has no room for yet, then one it has set. */
    pthread_key_t key;
    pthread_key_create(&key, NULL);
    int unset = bb10_getspecific(key) == NULL;
    pthread_setspecific(key, &failures);
    check("bb10_getspecific", unset && bb10_getspecific(key) == &failures
            && bb10_getspecific(key) == pthread_getspecific(key));
    pthread_key_delete(key);

    /* Where the message goes is the system's business; the call returns. */
    openlog("bb10-cxx20-tests", LOG_PID, LOG_USER);
    syslog(LOG_DEBUG, "syslog() from %s", "tests/libc.c");
    closelog();
    check("syslog", 1);

    printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

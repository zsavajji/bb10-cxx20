# bb10-cxx20

C++20 for BlackBerry 10. It extends
[XIAZY/blackberry10-toolchain](https://github.com/XIAZY/blackberry10-toolchain)
(clang 19, the armnto binutils, the BB10 10.3 SDK sysroot) with a modern C++
standard library: LLVM **libc++, libc++abi and libunwind 19.1.7**, built for
BB10 (QNX 6.6, ARMv7, softfp), and a driver, `bb10-clang++`, that compiles
`-std=gnu++20` against them.

The SDK's own C++ is GCC 4.6 or C++98 with Dinkumware's library. XIAZY's
image makes clang 19 usable for BB10 but keeps that library, so `std::span`,
`<ranges>`, `<format>`, `std::thread` and the rest of C++11–20 were not
available. With this, they are.

```sh
docker build -t bb10-cxx20 .
docker run --rm -v "$PWD:/src" -w /src bb10-cxx20 bb10-clang++ -O2 app.cpp -o app
```

## Getting it

**Docker image** (recommended). The `Dockerfile` starts from XIAZY's image
(pinned by digest), downloads the LLVM 19.1.7 release sources (checked
against their sha256), builds the runtimes into `/opt/bb10-cxx20`, builds
the tests, and puts `/opt/bb10-cxx20/bin` on `PATH`. It takes about 3
minutes.

**Prebuilt image.** `Dockerfile.release` is the same image made from a
release's tarball (checked against its sha256), without building anything:

```sh
docker build -f Dockerfile.release -t bb10-cxx20:19.1.7-8 .
```

Publishing a release also publishes that image to GitHub's registry
(`.github/workflows/docker.yml`):

```sh
docker pull ghcr.io/zsavajji/bb10-cxx20:latest
```

Both images exist for x86-64 and ARM64 (XIAZY's image has both), so on an
Apple Silicon Mac they run natively in Docker Desktop, OrbStack or Colima.

**Prebuilt tarball.** `bb10-cxx20.tar.gz` is the `/opt/bb10-cxx20` that
build produces. Unpack it into `/opt` of XIAZY's image (it needs that
image's clang, binutils and SDK at their usual paths):

```sh
docker run --rm -it -v "$PWD:/src" -w /src \
  ghcr.io/xiazy/blackberry10-toolchain@sha256:60ce49510a37ed92368cca010bbaabf97b12d209b9fab179e8491b266bb2578f \
  sh -c 'tar -xzf bb10-cxx20.tar.gz -C /opt && export PATH=/opt/bb10-cxx20/bin:$PATH && exec sh'
```

**By hand**, inside XIAZY's image:

```sh
scripts/fetch-llvm.py /tmp/llvm/llvm-project
scripts/build-runtimes.sh /tmp/llvm/llvm-project /opt/bb10-cxx20
```

## Using it

`bb10-clang` (C) and `bb10-clang++` (C++) take gcc-style arguments, like
XIAZY's `bb10-cc`, whose target flags and link line they keep.

```sh
bb10-clang++ -O2 -c engine.cpp                 # -std=gnu++20 unless -std= is given
bb10-clang++ -O2 engine.o -o engine            # static C++ runtime (the default)
bb10-clang++ -O2 -shared -o libfoo.so foo.cpp  # shared libraries too
bb10-clang++ -O2 -shared-libc++ main.cpp -o app  # with libc++_shared.so
```

CMake:

```sh
cmake -DCMAKE_TOOLCHAIN_FILE=/opt/bb10-cxx20/share/bb10-cxx20.cmake -B build
```

Autotools and plain Makefiles: `CC=bb10-clang CXX=bb10-clang++`, and
`--host=arm-unknown-nto-qnx6.5.0eabi` for configure scripts. Autoconf's
C++11 check fails under C++20 (its test assigns a `u8""` literal to
`const char *`, which C++20's `char8_t` forbids) and then appends
`-std=gnu++11` to `CXX`. Tell configure the compiler needs nothing (an
empty value means "none needed"):

```sh
./configure --host=arm-unknown-nto-qnx6.5.0eabi CC=bb10-clang CXX=bb10-clang++ \
    ac_cv_prog_cxx_cxx11=
```

Environment: `BB10_CC_VERBOSE=1` prints the clang and ld command lines;
`QNX_TARGET` points at another SDK target; `BB10_LTO_PLUGIN` names another
linker plugin for `-flto`.

### Link-time optimisation

`-flto` and `-flto=thin` work:

```sh
bb10-clang++ -O2 -flto -c engine.cpp
bb10-clang++ -O2 -flto engine.o -o engine
```

Objects compiled with `-flto` are LLVM bitcode. The driver loads LLVM's
linker plugin (`LLVMgold.so`) into the armnto `ld` on every link, so they
link whether or not `-flto` is repeated there. The plugin generates the code
at the `-O` level of the link line (`-O2` when it has none); `-flto=thin`
there selects ThinLTO, with one job per CPU.

Both images put the plugin where the armnto `ar`, `ranlib` and `nm` look for
it, so static libraries of such objects work. With the tarball unpacked by
hand, do that once:

```sh
mkdir -p /opt/bb10-toolchain/lib/bfd-plugins
ln -sf /usr/lib/llvm-19/lib/LLVMgold.so /opt/bb10-toolchain/lib/bfd-plugins/
```

CMake: `CMAKE_INTERPROCEDURAL_OPTIMIZATION` and `check_ipo_supported()` work
with the toolchain file.

### Profile-guided optimisation

Build with `-fprofile-generate=DIR` (when compiling and linking), run the
program on the phone as it is really used, copy the `.profraw` files from DIR,
merge them with the image's `llvm-profdata`, and build again with
`-fprofile-use`:

```sh
bb10-clang++ -O2 -flto=thin -fprofile-generate=/var/tmp/pgo app.cpp -o app
llvm-profdata merge -o app.profdata *.profraw
bb10-clang++ -O2 -flto=thin -fprofile-use=app.profdata app.cpp -o app
```

The profile is written when the program exits normally (`exit()` or a return
from `main()`). BB10 closes apps without that: such a program has to call
`__llvm_profile_write_file()` itself. DIR must be writable by the program. The
speed gain on a phone has not been measured with this toolchain.

### Profiling on the phone

`tools/profile/kevcap.sh HOST PROCESS` records QNX's kernel event trace while
the program runs and shows where its busiest thread (or the one named) spent
its time: per thread state and, for time blocked on another process, which
process and request.

### MADV_DONTNEED

BB10 does not give memory back for `posix_madvise(POSIX_MADV_DONTNEED)`: the
pages stay, with their contents, and the call takes about 80 µs per 4 KB page
(5 ms for 256 KB, 320 ms for 16 MB, on a Passport). `madvise()` here returns 0
without making it. Code from Linux that expects such pages to read as zero is
wrong on BB10 either way and has to `memset()` them; code that calls
`posix_madvise()` itself still pays for the call. To release memory, map over
the range again (`mmap` with `MAP_FIXED`).

### Porting from Linux

What code written for Linux expects and BB10 lacks or does another way.

**Structure packing.** The driver defines `__PRAGMA_PACK_PUSH_POP__`, as
QNX's GCC does. The SDK's `<_pack64.h>`, which 85 of its headers include,
pushes the packing only if that name is defined and otherwise sets it to 8;
and `<math.h>` includes it without ever including `<_packpop.h>`. Up to
v19.1.7-7 the driver did not define the name, so in a file that included
`<math.h>` or `<cmath>`, every structure after it was packed to 8: a member
with `alignas(16)` or more sat at offset 8 and its structure was aligned to 8,
while a file without `<math.h>` gave the same type its proper layout. (A WPE
WebKit port found 175 classes laid out differently in different files, and
its processes crashed at their start.) Only types with a member aligned to
more than 8 bytes are affected, and for those **objects built by v19.1.7-7 or
older do not match objects built now**: build everything again. The
runtimes have no such type (the three static libraries hold the same code as
before).

**`__clear_cache()`** (`__builtin___clear_cache`), which a JIT calls after it
writes code, works: it is `msync(start, length, MS_INVALIDATE_ICACHE)`.
(compiler-rt's, in the image's builtins, aborts.)

**`getauxval(AT_HWCAP)`** (`<sys/auxv.h>`) answers with Linux's ARM bits
(`HWCAP_NEON`, `HWCAP_VFPv3`, `HWCAP_IDIVA`, ...) from the kernel's system
page. Use it wherever a library would otherwise find NEON by running an
instruction and catching `SIGILL`: a BB10 thread that caught a `SIGILL`
cannot use the FPU afterwards, and the process dies. OpenSSL takes it with
`-DOSSL_IMPLEMENT_GETAUXVAL -include sys/auxv.h` in its `CFLAGS`. A library
that reads `/proc/self/auxv` or asks `__linux__` first (pixman) still needs a
patch, which can call it.

**`pthread_getattr_np()`** gives the stack of a running thread, which garbage
collectors ask for: `pthread_attr_getstack()` on its result is the lowest
address and the size.

**`bb10_getspecific()`** (`<bb10-cxx20/pthread.h>`) is `pthread_getspecific()`
inline. libc's takes two calls; a WPE WebKit port measured Speedometer 1.8 %
faster with its allocator's and its thread objects' reads done this way.

**Headers the SDK lacks:** `<syslog.h>` (the functions are in libc) and C11's
`<uchar.h>` (`char16_t` and `char32_t` only; libc has no `mbrtoc16()` family).
The SDK's `<libintl.h>` defines `printf`, `snprintf` and the rest of the family as
macros for `libintl_printf()` and so on; in C++, where they also rename `std::printf` and
any member function called `printf`, they are removed.

**`-ldl`, `-lpthread`, `-lrt`, `-latomic`** link: they are empty libraries,
since libc and `libbb10-cxx20-rt.a` have those functions.

Behaviour that two WPE WebKit ports for BB10 ran into, as they report it (not
checked here):

- `sched_yield()` lets only threads of the same priority run, so a spin lock
  that yields can hang against a thread of lower priority.
- `socketpair()` rejects `SOCK_SEQPACKET`.
- A process with threads should start children with `posix_spawn()`, not
  `fork()`.
- Threads start with flush-to-zero set in FPSCR: denormal numbers become 0
  until the thread clears bit 24.
- libm's `fmod()` is slow: about 600 ns on a Passport.
- Built with this toolchain, WebKit was as fast with `-O2` as with `-O3`, and
  ThinLTO over all of it linked and ran but gained nothing.

### Static or shared C++ runtime

- **Static (default).** libc++, libc++abi and libunwind go into the program,
  so nothing extra ships with it. They are built *hermetic*, with hidden
  symbols (as Android's NDK does), so each executable or shared library keeps
  its runtime to itself. This matters on BB10 because its libc and libm
  export a libgcc unwinder (`_Unwind_*`) that system libraries in the same
  process use. Do not pass C++ objects, or let exceptions escape, between
  modules that each have their own copy.
- **`-shared-libc++`.** Links `libc++_shared.so.1` (all three runtimes in one
  library, 1.5 MB) instead. Use this for programs made of several shared
  libraries that share C++ types, RTTI or exceptions. Ship
  `lib/libc++_shared.so.1` next to the program (in a .bar, under
  `native/lib`, which is on the app's `LD_LIBRARY_PATH`).

### Not for Cascades/Qt code

Qt 4.8 and Cascades on the phone are built with GCC 4.6 against the SDK's
Dinkumware library, so their C++ ABI for `std::` types and exceptions is not
libc++'s. Use this toolchain for programs and libraries that talk to the
system through C APIs (libc, Screen, EGL/GLES, BPS, sockets), such as a
browser engine process. Keep the Cascades UI on the SDK compiler, and connect
the two over a process boundary or a C interface.

## What is in it

| | |
|---|---|
| `bin/bb10-clang` | The driver (Python; `bb10-clang++` is a symlink). It compiles with clang for `armv7-none-eabi` with BB10's flags (`-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=softfp -D__QNX__ …`; every BB10 phone's CPU, Cortex-A9 or Krait, has NEON, and with it clang vectorizes integer loops: 7–10 times faster for byte and int16 loops on a Q10), with libc++'s headers ahead of the SDK's. It links with the armnto `ld`: `crt1.o`/`crti.o`/`crtn.o`, the C++ runtime, `libbb10-cxx20-rt.a`, `libm`, `libc` and compiler-rt's builtins. |
| `lib/libc++.a`, `libc++abi.a`, `libunwind.a` | The static runtime, hermetic. |
| `lib/libc++_shared.so.1` | The shared runtime. |
| `lib/libclang_rt.profile.a` | compiler-rt's profile runtime, for [PGO](#profile-guided-optimisation). |
| `lib/libbb10-cxx20-rt.a` | What BB10 lacks and every program may need: emulated TLS (`thread_local`, `src-rt/emutls.c`) and compiler-rt's atomic libcalls, `__dso_handle`, and libc functions QNX 6.6 lacks: `aligned_alloc`, `vasprintf`/`asprintf`, `getline`/`getdelim`, `memmem`, `memrchr`, `strchrnul`, `mkostemp`, `pipe2`, `dup3`, `madvise` (over `posix_madvise`; [`MADV_DONTNEED` does nothing](#madv_dontneed)), `malloc_usable_size` (over `_msize`), `wcsnlen`, `mbsnrtowcs`, `wcsnrtombs`; and `__clear_cache`, `getauxval` and `pthread_getattr_np` ([Porting from Linux](#porting-from-linux)). |
| `lib/libdl.a`, `libpthread.a`, `librt.a`, `libatomic.a` | Empty, for build systems that name them. |
| `include/c++/v1` | libc++'s headers. |
| `include/bb10-compat` | Small wrappers over SDK headers that libc++ or ported code trips on (below), and the headers the SDK lacks. |
| `share/bb10-cxx20.cmake` | CMake toolchain file. |
| `share/bb10-exidx.ld` | A linker script fragment (below). |
| `tests/` | The test programs, built (in the image and the tarball). |

### How it was made to work

libc++ has no QNX support, and BB10's libc is from 2014. The changes, all
in this repository:

- **Locale.** BB10 has no `locale_t` and no `*_l` functions, so libc++ gets
  a QNX locale layer (`patches/qnx.h`) on its "C"-locale fallbacks, as for
  Fuchsia, and its own ctype table, as for musl. QNX's `LC_*` constants are
  already bit masks, so `LC_*_MASK` are redefined to them.
- **libc++ configuration** (`scripts/build-runtimes.sh` edits libc++ with
  `sed`, and checks each edit took). No `<nl_types.h>` message catalogs. In
  `<filesystem>`: stat times in whole seconds and no `openat()` family, as on
  z/OS.
- **SDK headers** (`include/bb10-compat`): `<link.h>` (QNX has
  `<sys/link.h>`, with a `const` callback for `dl_iterate_phdr`).
  `<sys/cdefs.h>` and `<sys/siginfo.h>` stop Dinkumware's habit of putting
  the C library in `namespace std` (and keep the SDK headers' include
  guards working in C++). `<math.h>` and `<wchar.h>` drop the function-like
  macros (`cos`, `log`, `wcstod`, …) that break libc++'s overloads, and
  `<math.h>` the SDK's templates for mixed argument types. `<sys/platform.h>`
  survives clang's `<stdbool.h>` coming first in C++. `<stdlib.h>`,
  `<string.h>`, `<stdio.h>`, `<wchar.h>`, `<unistd.h>`, `<malloc.h>` and
  `<sys/mman.h>` declare the functions `libbb10-cxx20-rt.a` adds (and `MADV_*`, as QNX 7
  has them), and so do `<pthread.h>` and `<sys/auxv.h>`. `<syslog.h>` and
  `<uchar.h>` are new, `<libintl.h>` loses its `printf` macros in C++, and
  `<math.h>` pops the structure packing it pushes
  ([Porting from Linux](#porting-from-linux)). All of these, and the SDK's headers, are searched after the
  program's own `-I` and `-isystem` directories, so a library it brings
  (a newer ICU than the SDK's, say) takes precedence. `<strings.h>` is fixed for C++, and
  `<langinfo.h>` is a stub. `-D_HAS_C9X=1` shows the SDK's C99 math
  (`fpclassify`, `FP_NAN`), and `-D_NO_CPP_INLINES` hides its C++ overloads.
- **Exception tables.** The armnto linker script in XIAZY's binutils (2.45)
  has no rule for `.ARM.exidx`/`.ARM.extab`, so every inline function's
  unwind table became a section of its own outside the `PT_ARM_EXIDX` segment
  the unwinder reads, and exceptions could not unwind through those
  functions. `share/bb10-exidx.ld` adds the standard ARM rules to every link
  (`INSERT AFTER .rodata1`). `tests/build.sh` checks for this.
- **The unwinder ahead of the program's libraries.** libz, libscreen, liblzma
  and more of the SDK's shared libraries (19 in all, libc and libm among them) export the libgcc unwinder
  (`_Unwind_*`) linked into them. Named before the C++ runtime, as `-lz`
  always is, one of them supplied the unwinder instead of `libunwind.a`, and
  the first `throw` crashed. The driver links `libunwind.a` whole, before the
  program's objects and libraries (or `libc++_shared.so` first, so the loader
  searches it first). `tests/build.sh` checks for this.
- **`__dso_handle`**, which GCC's `crtbegin.o` normally defines, is in
  `libbb10-cxx20-rt.a`, one hidden copy per module. A shared library runs
  its static destructors from `__cxa_finalize` when it is unloaded, as with
  `crtbeginS.o`. BB10's `crt1.o` already runs `.init_array`, so
  constructors work.
- **One emulated-TLS and atomics table per process.** Their functions have
  default visibility and executables export them, so shared libraries bind
  to one copy.
- **Thread-local storage** is emulated (`-femulated-tls`): QNX 6.6's loader
  has no ELF TLS, so a `thread_local` access calls `__emutls_get_address`.
  `src-rt/emutls.c` is compiler-rt's emutls rewritten for QNX, with the same
  ABI. When the variable is already allocated in the thread it makes no call,
  lock or barrier (compiler-rt's took an acquire barrier and called
  `pthread_getspecific()` through the PLT): it reads the thread's array from
  `_cpupage_ptr->tls`, as libc's `__tls()` does. A thread's variables are
  freed in the last round of its key destructors, after the destructors of
  its `thread_local` objects (libc++abi runs them from a key made later).
  `tests/tlsbench` measures it.
- libc++'s **experimental features are on** (`-D_LIBCPP_ENABLE_EXPERIMENTAL`),
  which in libc++ 19 means `std::jthread`, `std::stop_token` and
  `std::osyncstream`. libc++ 20 no longer marks them experimental.

## Testing

`tests/build.sh OUT` builds every test with the installed toolchain. It
then checks that every symbol each binary imports exists in BB10's
`libc.so.3`/`libm.so.2` (or in the test's own libraries), and that no unwind
table is outside `PT_ARM_EXIDX`:

| Test | Checks |
|---|---|
| `headers.c`, `headers.cpp` | the SDK's C and POSIX headers compile, twice over (include guards), in C and C++; after them a member aligned to 16 is at offset 16, inside a `<_pack64.h>` region too; a member function called `printf` survives `<libintl.h>` (compile only) |
| `pack.c` | a program's `#pragma pack(push)` and `(pop)` around `<math.h>` pair up, in C and C++ (compile only) |
| `include-order.c` | a program's `-isystem` directory comes before the SDK's headers (compile only) |
| `libc` | the libc functions `libbb10-cxx20-rt.a` adds; `getauxval` reports NEON, `pthread_getattr_np` a stack that holds a local variable (main thread and another), `bb10_getspecific` what `pthread_getspecific` returns, `syslog` returns |
| `jit` | `__clear_cache`: code written to memory and rewritten in place 20000 times, in ARM and in Thumb mode, runs as last written |
| `cxx20` | concepts, `<=>`, `std::span`, `<bit>`, ranges, `<numbers>`, `<charconv>`, `<format>`, `source_location`, containers, `variant`/`optional`, RTTI, exceptions (nested too), `std::thread`, atomics (64-bit too), `thread_local`, mutexes, `condition_variable`, `jthread`/`stop_token`, `latch`/`barrier`/`semaphore`, `atomic::wait`, `call_once`, iostreams, `<regex>`, `<filesystem>` |
| `cxx20-shared` | the same, with `-shared-libc++` |
| `exceptions` | throw and catch, each step named before it runs: in one function, through 6 frames with cleanups, a destructor while unwinding, `std::out_of_range` from libc++, rethrow, `exception_ptr` |
| `exceptions-thumb` | the same, compiled with `-mthumb` (the runtimes are ARM code) |
| `exceptions-z`, `exceptions-z-shared` | the same, linked with `-lz` (an SDK library that exports libgcc's unwinder), with the static runtime and with `-shared-libc++` |
| `modules` + `libshape.so` | with `-shared-libc++`: virtual calls, RTTI, an exception thrown in a library and caught in the program by its base class, `thread_local` across the boundary |
| `dlopen` + `plugin.so` | a C program loads a C++ plugin with the static runtime, which uses exceptions inside. `dlclose()` runs the plugin's static destructors. Linked with `-ldl -lpthread -lrt -latomic` |
| `tlsbench` | `thread_local`: ns per access in the main thread and in two threads, against a global; per-thread values, alignment 16, a constructor and a destructor, 100 variables (the thread's array grows), 80 threads that exit, destructors run before the thread's variables are freed |
| `modules-lto` | `-flto`: the `modules` test with the static runtime and its library as an archive of bitcode objects, indexed by the armnto `ar` |
| `tlsbench-lto` | `-flto=thin`: `tlsbench` (emulated TLS in code the linker plugin generates) |
| `pgo` | `-fprofile-generate`: the profile runtime finds the program's counters and writes them |
| `cmake-test` | the CMake toolchain file: a C++20 program, a static and a shared library, `Threads::Threads`, `check_ipo_supported()`; the program and the static library with `INTERPROCEDURAL_OPTIMIZATION` |

On the phone, copy the folder (`/opt/bb10-cxx20/tests` in the image or the
tarball) over, for example to `/accounts/1000/shared/misc/bb10-cxx20-tests`,
and from a terminal (term51, or SSH):

```sh
cp -R /accounts/1000/shared/misc/bb10-cxx20-tests ~/ && cd ~/bb10-cxx20-tests
chmod +x * && sh run-tests.sh
```

(The copy into the terminal's home is for the execute permission, which
files on the shared storage may not get.)

Each test prints one line per check and ends with `all passed` or `FAILED`.

`Operation not permitted` instead of a test's output is not the test: it is
BB10's pathtrust. An i-node it has refused once stays refused until the
phone restarts, also for a new file that gets the same i-node, so a freshly
copied program can be refused before it has ever run. Copy that file again
(`cp jit jit2 && ./jit2`), or restart the phone.

### Status

Everything builds and links. The checks above pass: every import is found on
BB10, the unwind tables are complete, and the static runtime exports nothing.

**Every test passes on a phone** (MSM8960, OS 10.3.3), run from a .bar
(bb10-webkit's test package). Before that, every test that threw crashed.
libc++abi read the catch clauses' `R_ARM_TARGET2` type_info pointers as on
Linux (GOT-relative), but armnto's `ld` writes them PC-relative, as QNX's
GCC expects. `scripts/build-runtimes.sh` patches libc++abi to read them
PC-relative on QNX.

**Every test, the newer ones too** (`exceptions-z*`, the `-lto` ones,
`cmake-test`, `pgo`, `libc`'s `MADV_DONTNEED` check), passes on a Passport
(OS 10.3.3, 2026-11-27, run as root over SSH). There too, a program built with
`-fprofile-generate` wrote its profile at exit, and `-fprofile-use` took it.

**v19.1.7-8's tests pass on a Passport** (OS 10.3.3, 2026-12-28, as root over
SSH): `jit`, `exceptions-thumb`, the new checks in `libc` (`getauxval`,
`pthread_getattr_np`, `bb10_getspecific`, `syslog`), `cxx20`'s
`hardware_concurrency`, which now has to equal the kernel's count of cores
(`_syspage_ptr->num_cpu`), and all the older ones. In `jit`, code rewritten
without `__clear_cache` ran as it was before in 39842 of 40000 tries; with
it, never. Not in one run, though: a few files of each fresh copy answered
`Operation not permitted` (see below), so each test passed in at least one
of three copies.

`tlsbench` passes on a phone (OS 10.3.3, 2026-11-16, run as a plain
executable): 33 ns per `thread_local` access, against 66 ns with compiler-rt's
emutls. Built with that older runtime it also fails its destructor checks:
the destructors of a thread's `thread_local` objects did not run at thread
exit.

## Limitations

- **"C" locale only.** `std::locale("")` and named locales throw; UTF-8
  text is fine as bytes. (BB10's libc has no `newlocale`.)
- No `std::chrono` time zone database (`tzdb`), and no `from_chars` for
  floating point (libc++ 20).
- File times in `<filesystem>` have one-second resolution, and
  `remove_all` works by path (no `openat`).
- `temp_directory_path()` is `$TMPDIR`, or else `/var/tmp`, not `/tmp`:
  on BB10 `/tmp` links to `/dev/shmem`, where procnto's shared memory
  objects overlay a directory of the root filesystem. A `mkdir` there can
  land on either and a lookup finds only procnto's entries, so
  `create_directories`, `rename` and `remove_all` fail there (`EEXIST`,
  `EXDEV`, `EBADF`) and leave entries `ls /tmp` lists but no path reaches.
- `thread_local` costs a call to `__emutls_get_address` per access (emulated
  TLS), a short one: see `tests/tlsbench`.
- XIAZY's driver adds `-lbps` to executables; this one does not. Add it if
  you use BPS.
- ARM only (the phones). XIAZY's image also targets the x86 simulator; the
  runtimes here are not built for it.

## Layout

```
bin/bb10-clang            driver (bb10-clang++ links to it)
cmake/bb10-cxx20.cmake    CMake toolchain file
include/bb10-compat/      SDK header wrappers
ld/bb10-exidx.ld          ARM unwind table rules for the armnto linker
patches/qnx.h             libc++ locale layer for QNX
src-rt/                   libbb10-cxx20-rt.a sources (besides compiler-rt's)
scripts/fetch-llvm.py     download and check the LLVM 19.1.7 sources
scripts/build-runtimes.sh patch and build the runtimes, install a prefix
tests/                    test programs, build.sh, run-tests.sh
Dockerfile                XIAZY's image + this, built from source
Dockerfile.release        XIAZY's image + a release's prebuilt tarball
.github/workflows/        publishes Dockerfile.release's image to ghcr.io
```

## License

This repository is under the MIT License (`LICENSE`). LLVM's libc++,
libc++abi, libunwind and compiler-rt, which the build downloads and the
prebuilt runtimes are made from, are under the Apache License 2.0 with LLVM
Exceptions; the prebuilt runtimes carry that license. An installed prefix
has both in `share/licenses/`. Programs linked with the runtimes need not
carry LLVM's license (that is what the LLVM Exceptions are for).

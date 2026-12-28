#!/bin/sh
# Builds the tests into OUT (default out/tests) with the toolchain at
# BB10_CXX20 (default /opt/bb10-cxx20), and checks that every symbol they
# import is in BB10's libc/libm or in libc++_shared.so. Then copy OUT to the
# phone and run run-tests.sh there.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:-out/tests}
TC=${BB10_CXX20:-/opt/bb10-cxx20}
CXX="$TC/bin/bb10-clang++"
CC="$TC/bin/bb10-clang"
B=/opt/bb10-toolchain/bin/arm-unknown-nto-qnx6.5.0eabi-
LIB=${QNX_TARGET:-/opt/bb10-sdk/target/qnx6}/armle-v7/lib
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)

# The SDK's headers, in C and in C++ (compile only).
"$CC" -fsyntax-only "$HERE/headers.c"
"$CXX" -fsyntax-only "$HERE/headers.cpp"
# <stdbool.h> before the SDK's headers in C++ (clang defines _Bool there).
printf '#include <stdbool.h>\n#include <stdint.h>\n#include <cstdint>\n' | "$CXX" -fsyntax-only -x c++ -
# The structure packing around the SDK's <math.h>.
"$CC" -fsyntax-only "$HERE/pack.c"
"$CXX" -fsyntax-only -x c++ "$HERE/pack.c"
# A program's -isystem directories come before the SDK's headers.
"$CC" -fsyntax-only -isystem "$HERE/shadow" "$HERE/include-order.c"
"$CXX" -fsyntax-only -isystem "$HERE/shadow" -x c++ "$HERE/include-order.c"

"$CXX" -O2 "$HERE/cxx20.cpp" -o "$OUT/cxx20"
"$CXX" -O2 -shared-libc++ "$HERE/cxx20.cpp" -o "$OUT/cxx20-shared"
"$CXX" -O2 -shared-libc++ -shared "$HERE/shape.cpp" -o "$OUT/libshape.so" -Wl,-soname,libshape.so
"$CXX" -O2 -shared-libc++ "$HERE/modules.cpp" -o "$OUT/modules" -L"$OUT" -lshape
"$CXX" -O2 -shared "$HERE/plugin.cpp" -o "$OUT/plugin.so"
# With the libraries Linux has these functions in: empty ones here.
"$CC" -O2 "$HERE/dlopen.c" -o "$OUT/dlopen" -ldl -lpthread -lrt -latomic
"$CC" -O2 -Wall -Werror "$HERE/libc.c" -o "$OUT/libc"
# __clear_cache(): libbb10-cxx20-rt.a's, not the builtins' (which aborts).
"$CC" -O2 "$HERE/jit.c" -o "$OUT/jit"
if "${B}nm" "$OUT/jit" | grep -q compilerrt_abort; then
    echo "jit: __clear_cache is compiler-rt's"
    exit 1
fi
# thread_local: speed, and behaviour.
"$CXX" -O2 "$HERE/tlsbench.cpp" -o "$OUT/tlsbench"
# Link-time optimisation: the modules test with its library as an archive of
# bitcode objects, which the armnto ar has to index, and tlsbench with ThinLTO.
"$CXX" -O2 -flto -c "$HERE/shape.cpp" -o "$OUT/shape-lto.o"
"${B}ar" rcs "$OUT/libshape-lto.a" "$OUT/shape-lto.o"
"$CXX" -O2 -flto "$HERE/modules.cpp" "$OUT/libshape-lto.a" -o "$OUT/modules-lto"
"$CXX" -O2 -flto=thin "$HERE/tlsbench.cpp" -o "$OUT/tlsbench-lto"
rm -f "$OUT/shape-lto.o" "$OUT/libshape-lto.a"
# PGO: an instrumented program, with ThinLTO.
"$CC" -O2 -flto=thin -fprofile-generate "$HERE/pgo.c" -o "$OUT/pgo"
# Exceptions, step by step.
"$CXX" -O2 "$HERE/exceptions.cpp" -o "$OUT/exceptions"
# Thumb code (what a program with a JIT for ARMv7 is built as) over the ARM runtime.
"$CXX" -O2 -mthumb "$HERE/exceptions.cpp" -o "$OUT/exceptions-thumb"
# With an SDK library that exports libgcc's unwinder ahead of the C++ runtime.
"$CXX" -O2 "$HERE/exceptions.cpp" -lz -o "$OUT/exceptions-z"
"$CXX" -O2 -shared-libc++ "$HERE/exceptions.cpp" -lz -o "$OUT/exceptions-z-shared"
# A file under its SONAME: symlinks do not survive copying to the phone.
cp "$TC/lib/libc++_shared.so.1" "$OUT/"

rm -rf "$OUT/cmake-build"
cmake -S "$HERE/cmake" -B "$OUT/cmake-build" -DCMAKE_TOOLCHAIN_FILE="$TC/share/bb10-cxx20.cmake" \
    -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$OUT/cmake-build" >/dev/null
cp "$OUT/cmake-build/cmake-test" "$OUT/cmake-build/libcounter.so" "$OUT/"
rm -rf "$OUT/cmake-build"

# Every import must have a definition on the phone.
defined=$(mktemp)
for lib in "$LIB/libc.so.3" "$LIB/libm.so.2" "$OUT/libc++_shared.so.1" "$OUT/libshape.so" "$OUT/libcounter.so"; do
    "${B}nm" -D --defined-only "$lib" | awk '{ print $3 }'
done | sort -u >"$defined"
status=0
for f in cxx20 cxx20-shared modules modules-lto dlopen libc jit tlsbench tlsbench-lto pgo exceptions exceptions-thumb exceptions-z exceptions-z-shared cmake-test libshape.so plugin.so libc++_shared.so.1; do
    missing=$("${B}nm" -D --undefined-only "$OUT/$f" | awk '$1 == "U" { print $2 }' | sort -u | comm -23 - "$defined")
    if [ -n "$missing" ]; then
        echo "$f: not on BB10: $missing"
        status=1
    fi
    # The unwind tables have to be in the segment the unwinder reads.
    if "${B}readelf" -SW "$OUT/$f" | grep -q '\.ARM\.exidx\.'; then
        echo "$f: stray .ARM.exidx.* sections"
        status=1
    fi
    # The unwinder is this toolchain's, not the libgcc one SDK libraries export:
    # linked in with the static runtime, else from libc++_shared.so, loaded first.
    needed=$("${B}readelf" -d "$OUT/$f" | awk '/NEEDED/ { print $NF }')
    case $needed in
    "[libc++_shared.so.1]"*) ;;
    *libc++_shared*)
        echo "$f: libc++_shared.so.1 is not the first library needed"
        status=1 ;;
    *)
        if "${B}nm" -D --undefined-only "$OUT/$f" | grep -q '_Unwind_\|__gnu_unwind'; then
            echo "$f: imports the unwinder"
            status=1
        fi ;;
    esac
done
rm -f "$defined"
cp "$HERE/run-tests.sh" "$OUT/"
[ $status = 0 ] && echo "built: $OUT"
exit $status

#!/usr/bin/env bash
# Cross-compiles the Windows x64 TAS client on Linux. Tested on Ubuntu 24.04.
#
#   sudo apt install build-essential cmake ninja-build mingw-w64 nasm python3 git curl \
#                    libsdl1.2-dev libssl-dev libzstd-dev libopus-dev
#   scripts/build-windows.sh
#
# Result: build/out/zandronum_tas.exe and build/out/OpenAL32.dll
set -euo pipefail

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SRC=$ROOT/zandronum
B=$ROOT/build
PFX=$B/pfx
JOBS=${JOBS:-$(nproc)}
CROSS=x86_64-w64-mingw32
mkdir -p "$B/deps" "$B/bin" "$B/out" "$PFX/lib" "$PFX/include"

cat > "$B/toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_C_COMPILER $CROSS-gcc-posix)
set(CMAKE_CXX_COMPILER $CROSS-g++-posix)
set(CMAKE_RC_COMPILER $CROSS-windres)
set(CMAKE_FIND_ROOT_PATH /usr/$CROSS $PFX)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
EOF

# Zandronum's build calls "windres" and "windres.exe".
printf '#!/bin/sh\nexec %s-windres "$@"\n' "$CROSS" > "$B/bin/windres"
chmod +x "$B/bin/windres"
cp "$B/bin/windres" "$B/bin/windres.exe"

fetch() { # url directory
	[ -d "$B/deps/$2" ] && return
	mkdir -p "$B/deps/$2.tmp"
	curl -fsSL "$1" | tar xz -C "$B/deps/$2.tmp" --strip-components=1
	mv "$B/deps/$2.tmp" "$B/deps/$2"
}

fetch https://github.com/facebook/zstd/archive/refs/tags/v1.5.6.tar.gz zstd
fetch https://github.com/openssl/openssl/archive/refs/tags/openssl-3.0.15.tar.gz openssl
fetch https://github.com/kcat/openal-soft/archive/refs/tags/1.24.3.tar.gz openal-soft

if [ ! -f "$PFX/lib/libzstd.a" ]; then
	make -C "$B/deps/zstd/lib" -j"$JOBS" libzstd.a CC=$CROSS-gcc-posix AR=$CROSS-ar OS=Windows_NT
	cp "$B/deps/zstd/lib/libzstd.a" "$PFX/lib/"
	cp "$B"/deps/zstd/lib/*.h "$PFX/include/"
fi

if [ ! -f "$PFX/lib/libcrypto.a" ]; then
	(
		cd "$B/deps/openssl"
		export CC=$CROSS-gcc-posix AR=$CROSS-ar RANLIB=$CROSS-ranlib RC=$CROSS-windres
		./Configure mingw64 no-shared no-tests no-asm no-module no-engine
		make build_generated
		make -j"$JOBS" libcrypto.a
	)
	cp "$B/deps/openssl/libcrypto.a" "$PFX/lib/"
	cp -r "$B/deps/openssl/include/openssl" "$PFX/include/"
fi

if [ ! -f "$B/out/OpenAL32.dll" ]; then
	cmake -G Ninja -S "$B/deps/openal-soft" -B "$B/openal" -DCMAKE_TOOLCHAIN_FILE="$B/toolchain.cmake" \
		-DCMAKE_BUILD_TYPE=Release -DALSOFT_UTILS=OFF -DALSOFT_EXAMPLES=OFF \
		-DCMAKE_SHARED_LINKER_FLAGS="-static -s"
	ninja -C "$B/openal" -j"$JOBS" OpenAL
	cp "$B/openal/OpenAL32.dll" "$B/out/"
fi

# Code generators that have to run on the build machine. FMOD_INCLUDE_DIR is only
# there because the unused Linux target output_sdl insists on a value.
cmake -G Ninja -S "$SRC" -B "$B/native" -DCMAKE_BUILD_TYPE=Release -DNO_SOUND=ON -DNO_GL=ON -DNO_GTK=ON \
	-DFMOD_INCLUDE_DIR="$B/native" -DCMAKE_CXX_FLAGS="-w -fpermissive -fno-strict-aliasing"
ninja -C "$B/native" -j"$JOBS" lemon re2c updaterevision zipdir arithchk qnan

# NO_SOUND=ON only skips CMake's search for FMOD, Opus and RNNoise. The NO_FMOD
# define selects the OpenAL sound code.
cmake -G Ninja -S "$SRC" -B "$B/win64" -DCMAKE_TOOLCHAIN_FILE="$B/toolchain.cmake" \
	-DIMPORT_EXECUTABLES="$B/native/ImportExecutables.cmake" -DCMAKE_BUILD_TYPE=Release \
	-DOPENSSL_CRYPTO_LIBRARY="$PFX/lib/libcrypto.a" -DOPENSSL_INCLUDE_DIR="$PFX/include" \
	-DSSL_EAY="$PFX/lib/libcrypto.a" -DLIB_EAY="$PFX/lib/libcrypto.a" \
	-DZSTD_LIBRARY="$PFX/lib/libzstd.a" -DZSTD_INCLUDE_DIR="$PFX/include" \
	-DNO_SOUND=ON -DNO_ASM=ON \
	-DFORCE_INTERNAL_ZLIB=ON -DFORCE_INTERNAL_JPEG=ON -DFORCE_INTERNAL_BZIP2=ON \
	-DCMAKE_CXX_FLAGS="-DNO_FMOD=1 -DWIN32 -DSTRSAFE_NO_DEPRECATE=1 -w -fpermissive -fno-strict-aliasing" \
	-DCMAKE_EXE_LINKER_FLAGS="-static"

rm -f "$B/win64/zandronum.exe"
# The step after linking calls a plain "objcopy" to split off debug symbols and can
# fail in a cross build. The exe is complete by then, so check for that instead.
PATH=$B/bin:$PATH ninja -C "$B/win64" -j"$JOBS" zdoom || [ -f "$B/win64/zandronum.exe" ]
$CROSS-strip -o "$B/out/zandronum_tas.exe" "$B/win64/zandronum.exe"
ls -l "$B/out"

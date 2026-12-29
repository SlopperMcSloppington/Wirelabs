#!/bin/sh
set -eu
: "${F:?set F to FLTK source}" "${S:?set S to libsodium src/libsodium}"
cargo build -Z build-std=std,panic_unwind --manifest-path mls/Cargo.toml --release --target i686-win7-windows-gnu
i686-w64-mingw32-windres Wirelabs.rc -O coff -o icon.o
i686-w64-mingw32-g++ -std=c++11 -Os -static -s -mwindows -D_WIN32_WINNT=0x0601 -DSODIUM_STATIC -I"$F" -I"$S/include" main.cpp mls/target/i686-win7-windows-gnu/release/libwirelabs_mls.a icon.o "$F/lib/libfltk.a" "$S/.libs/libsodium.a" -lws2_32 -liphlpapi -lole32 -luuid -lcomctl32 -lgdi32 -lcomdlg32 -lwinspool -ladvapi32 -luserenv -lntdll -lbcrypt -lsecur32 -o Wirelabs.exe

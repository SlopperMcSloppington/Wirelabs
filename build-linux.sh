#!/bin/sh
set -eu
cargo build --manifest-path mls/Cargo.toml --locked --release
lib=mls/target/release/libwirelabs_mls.a
g++ -std=c++11 -Os $(fltk-config --cxxflags) main.cpp "$lib" $(fltk-config --ldflags) -lsodium -ldl -pthread -o wirelabs
g++ -std=c++11 test.cpp "$lib" -lsodium -ldl -pthread -o network-test
./network-test
if [ -n "${DISPLAY:-}" ]; then
 g++ -std=c++11 $(fltk-config --cxxflags) gui-test.cpp "$lib" $(fltk-config --ldflags) -lsodium -ldl -pthread -o gui-test
 ./gui-test
fi

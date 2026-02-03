#!/bin/sh
set -xue

test_includeos() {
  nix-shell --run 'cmake src/CMakeLists.txt -B ./build && cmake --build build'
  boot ./build/verify.elf.bin
}

test_linux() {
  clang++ -std=c++23 -DLINUX=1 src/verify.cpp -o verify
  ./verify
}

case "$TARGET" in
  linux) test_linux ;;
  includeos) test_includeos ;;
esac


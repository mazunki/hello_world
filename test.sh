#!/bin/sh
set -xue
COUNT=20

log() {
  tee /dev/stderr |
     awk '/==BEGIN_TRACE==/,/==END_TRACE==/' |
     tee ./benchmarks/"$1"-"${n}".csv;
}

test_includeos() {
  nix-shell --run 'cmake src/CMakeLists.txt -B ./build && cmake --build build'
  for n in $(seq $COUNT); do
    boot ./build/verify.elf.bin | log includeos
  done
}

test_linux() {
  clang++ -std=c++23 -DLINUX=1 src/verify.cpp -o verify
  for n in $(seq $COUNT); do
    ./verify | log linux
  done
}

case "$TARGET" in
  linux) test_linux ;;
  includeos) test_includeos ;;
esac

sed -i '/^==.*==$/d' benchmarks/*.csv

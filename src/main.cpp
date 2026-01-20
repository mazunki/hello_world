#include <chrono>
#include <cstdio>
#include <print>
#include <sys/mman.h>
#ifndef LINUX
#include <os>
#endif

#define SAMPLES  8
#define ROUNDS   10
using stamp = std::chrono::steady_clock;

using T = uint8_t;
static T *ps[SAMPLES] = {nullptr};

static inline T* please(size_t bytes) {
    //return T malloc(bytes);
    return (T*) mmap(NULL, bytes, PROT_READ|PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
}

static inline void thanks(T* addr, size_t bytes) {
  //free((void*)addr);
  munmap(addr, bytes);
}

static inline void incremental_growth() {
  for (int mult = 0; mult < 24; ++mult) {  // 2^24 = 16 MiB
    std::size_t size = std::size_t{1} << mult;
    std::size_t number = size / sizeof(T);

    auto t_alloc0 = stamp::now();
    for (size_t n = 0; n < SAMPLES; ++n) {
      ps[n] = please(size);
    }
    auto t_alloc1 = stamp::now();

    for (int n = 0; n < SAMPLES; ++n) {
      if (!ps[n]) std::fprintf(stderr, "%s\n", "null mmap");
    }

    auto t_use0 = stamp::now();
    for (size_t n = 0; n < SAMPLES; ++n) {
      for (size_t i=0; i < number; i++) {
        ps[n][i] = 42;
      }
    }
    auto t_use1 = stamp::now();

    auto t_free0 = stamp::now();
    for (size_t n = 0; n < SAMPLES; ++n) {
      thanks(ps[n], size);
    }
    auto t_free1 = stamp::now();

    auto t_alloc = std::chrono::duration_cast<std::chrono::nanoseconds>(t_alloc1 - t_alloc0).count();
    auto t_use   = std::chrono::duration_cast<std::chrono::nanoseconds>(t_use1  - t_use0  ).count();
    auto t_free  = std::chrono::duration_cast<std::chrono::nanoseconds>(t_free1  - t_free0 ).count();

    std::println("{};{};{};{}", size, t_alloc, t_use, t_free);
  }
}

int main() {
  std::println("alloc_size;t_alloc_ns;t_use_ns;t_free_ns");
  for (int i = 0; i < ROUNDS; ++i) {
    incremental_growth();
  }

  std::println();
#ifndef LINUX
  os::shutdown();
#endif
}

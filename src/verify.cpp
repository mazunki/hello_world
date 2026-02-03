#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include <tuple>
#include <print>
#include <random>

#include <cstdio>
#include <print>
#include <sys/mman.h>
#ifndef LINUX
#include <os>
#endif

#include "buddy.hpp"
#include "profile.cpp"

typedef std::tuple<uintptr_t, size_t> allocation_t;

#include <random>

struct rng_t {
  std::mt19937_64 rng_algo;

  explicit rng_t(uint64_t seed)
    : rng_algo(seed) {}

  // uniform [0,1)
  double dice() {
    return (rng_algo() >> 11) * (1.0 / (1ULL << 53)); // [0,1)
  }

  // uniform integer [min, max]
  static inline uint64_t mulhi_u64(uint64_t a, uint64_t b) {
    __uint128_t p = ( __uint128_t)a * b;
    return (uint64_t)(p >> 64);
  }

  size_t between(size_t min, size_t max) {
    uint64_t span = (uint64_t)(max - min + 1);
    uint64_t r = rng_algo();
    uint64_t v = mulhi_u64(r, span);   // unbiased mapping for uniform r
    return (size_t)(min + v);
  }

  /* pareto implementation which avoids pow()
   * alpha = how often we grow exponent
   * smaller alpha => heavier tail. i.e. more big numbers
   */
  size_t allocation_size(size_t min_size, size_t max_size, double alpha) {
    double p = std::exp(-alpha); // or tune manually

    // convert p to fixed-point
    uint64_t p_fp = (uint64_t)(p * (double)UINT64_MAX);

    size_t size = min_size;
    while (size < max_size) {
      if (rng_algo() > p_fp) break; // stop growing
      size <<= 1;
    }

    // add mantissa within the last octave for "continuous" feel
    // pick in [size, min(2*size, max_size)]
    size_t hi = size < (max_size >> 1) ? (size << 1) : max_size;
    return between(size, hi);
  }
};

bool test_allocator(buddy_resource& bud, const uint64_t seed) {
  std::vector<allocation_t> allocations;

  alloc_profile prof;
  profiled_buddy pb{bud, prof};

  rng_t rng{/*seed=*/seed};

  try {
    while (true) {
      bool do_alloc = (allocations.empty()) || ((rng.rng_algo() % 1000) >= 300);

      if (do_alloc) {
        //size_t alloc_exponent1 = rng.between(12, 18);
        //size_t alloc_exponent2 = rng.between(4, 10);
        //size_t alloc_size = (1 << alloc_exponent1) + (1<<alloc_exponent2);
        size_t alloc_size = rng.allocation_size(4096, 1<<20, 0.7);

        uintptr_t addr = pb.malloc(alloc_size);
        pb.touch(addr, alloc_size);
        allocations.push_back({addr, alloc_size});

        // std::println("<{:#x}, {}> (total {})", addr, alloc_size, allocations.size());
      } else {
        auto i = rng.between(0, allocations.size()-1);
        auto [addr, sz] = allocations.at(i);

        // std::println("dropping <{:#x}, {}>", addr, sz);
        pb.free(addr, sz);
        allocations.erase(allocations.begin() + i);
      }
    }
  } catch (const std::bad_alloc&) {
    std::println("full! {} allocations", allocations.size());
  }

  prof.report();
  prof.dump_csv();

  std::ranges::sort(allocations);
  for (size_t i = 1; i < allocations.size(); i++) {
    auto [a0, sz0] = allocations.at(i-1);
    auto [a1, sz1] = allocations.at(i);

    if ((a0 + sz0) > a1) {
      std::println("bad alloc at 0x{:#x} (+{} bytes) (overlaps with 0x{:#x} @ {} bytes)", a0, sz0, a1, sz1);
      return false;
    }
  }
  return true;
}

void run(mem_config& cfg, uint64_t seed) {
    buddy_resource buddy(cfg, {.min_block=16});
    buddy.dump_state();

    std::println("starting test (seed={})", seed);
    if(test_allocator(buddy, seed)) {
      std::println("ok!");
    } else {
      std::println("bad allocator!");
    };

    std::println("test finished");
    buddy.dump_state();
}

int main() {
  size_t sz = 1 << 22; // 2^25 = 32 MiB
  void *p = mmap(nullptr, sz, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);

  auto start = reinterpret_cast<uintptr_t>(p);
  auto end = start + sz;

  mem_config cfg{
    .region = mem_region{ .start=start, .end=end },
    .overbooking = false,
  };

  // run(cfg, 0xDEAD'BEEF);
  run(cfg, time(0));

  munmap(p, sz);

  std::println();
#ifndef LINUX
  os::shutdown();
  os::halt();
#endif
}

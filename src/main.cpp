#include <chrono>
#include <cstdio>
#include <print>
#include <sys/mman.h>
#ifndef LINUX
#include <os>
#endif

#define SAMPLES  8
#define ROUNDS   16

static int* ps[SAMPLES] = {nullptr};

int main() {
    using clock = std::chrono::steady_clock;

    std::println("alloc_size;t_alloc_ns;t_use_ns;t_free_ns");

    //for (int mult = 0; mult < 13; ++mult) {
    for (int i = 0; i < ROUNDS; ++i) {
    for (int mult = 0; mult < 24; ++mult) {
            std::size_t size = std::size_t{1} << mult;
            std::size_t number = size / sizeof(int);

            auto t0 = clock::now();
            for (size_t n = 0; n < SAMPLES; ++n) {
                //ps[n] = (int*) malloc(size*sizeof(int));
                ps[n] = (int*) mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
            }
            auto t1 = clock::now();

            for (int n = 0; n < SAMPLES; ++n) {
                if (!ps[n]) std::fprintf(stderr, "null mmap\n");
            }

            auto t2 = clock::now();
            for (size_t n = 0; n < SAMPLES; ++n) {
                for (size_t i=0; i < number; i++) {
                  //ps[n][i] = 42;
                }
                *ps[n] = 42;
            }
            auto t3 = clock::now();

            auto t4 = clock::now();
            for (size_t n = 0; n < SAMPLES; ++n) {
                //free((void*)ps[n]);
                munmap(ps[n], size);
            }
            auto t5 = clock::now();

            auto t_alloc = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count();
            auto t_use   = std::chrono::duration_cast<std::chrono::nanoseconds>(t3 - t2).count();
            auto t_free  = std::chrono::duration_cast<std::chrono::nanoseconds>(t5 - t4).count();

            std::println("{};{};{};{}", size, t_alloc, t_use, t_free);
        }
    }

  std::println();
#ifndef LINUX
    os::shutdown();
#endif
}

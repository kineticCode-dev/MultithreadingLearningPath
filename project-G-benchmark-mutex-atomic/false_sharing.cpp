// Project G.2 -- Empirical demonstration of false sharing and its fix with
// alignas(64).
//
// Two threads each update their own std::atomic<int> counter, logically
// completely independent from the other thread's. In the first version
// (AdjacentCounters) the two counters are two consecutive fields of the
// same struct: they almost certainly end up on the same 64-byte cache
// line, and every write by one thread invalidates the cache line for the
// other core too, even though the two threads never touch the same
// variable. In the second version (PaddedCounters) each counter is
// aligned and padded to occupy an entire cache line by itself: the
// "phantom" contention disappears, and the timings prove it.
//
// Build:
//   g++ -std=c++20 -O2 -pthread false_sharing.cpp -o false_sharing

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

constexpr int ITERATIONS = 200'000'000;
constexpr std::size_t CACHE_LINE_SIZE = 64;

// ---------------------------------------------------------------------
// Layout 1: two adjacent atomic<int> in memory -> same cache line
// ---------------------------------------------------------------------
struct AdjacentCounters {
    std::atomic<int> a{0};
    std::atomic<int> b{0};
};

// ---------------------------------------------------------------------
// Layout 2: each counter padded to occupy an entire cache line, so 'a'
// and 'b' can never share the same line.
// ---------------------------------------------------------------------
struct alignas(CACHE_LINE_SIZE) PaddedCounter {
    std::atomic<int> value{0};
    char padding[CACHE_LINE_SIZE - sizeof(std::atomic<int>)];
};

struct PaddedCounters {
    PaddedCounter a;
    PaddedCounter b;
};

template <typename Layout>
double runTest(Layout &data) {
    auto start = std::chrono::steady_clock::now();

    std::thread t1([&] {
        for (int i = 0; i < ITERATIONS; ++i) {
            if constexpr (std::is_same_v<Layout, AdjacentCounters>) {
                data.a.fetch_add(1, std::memory_order_relaxed);
            } else {
                data.a.value.fetch_add(1, std::memory_order_relaxed);
            }
        }
    });
    std::thread t2([&] {
        for (int i = 0; i < ITERATIONS; ++i) {
            if constexpr (std::is_same_v<Layout, AdjacentCounters>) {
                data.b.fetch_add(1, std::memory_order_relaxed);
            } else {
                data.b.value.fetch_add(1, std::memory_order_relaxed);
            }
        }
    });

    t1.join();
    t2.join();

    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

int main() {
    std::printf("=== Project G.2 - False sharing and the alignas(64) fix ===\n");
    std::printf("Iterations per thread: %d\n", ITERATIONS);
    std::printf("sizeof(AdjacentCounters) = %zu bytes\n", sizeof(AdjacentCounters));
    std::printf("sizeof(PaddedCounter)    = %zu bytes\n", sizeof(PaddedCounter));
    std::printf("sizeof(PaddedCounters)   = %zu bytes\n\n", sizeof(PaddedCounters));

    AdjacentCounters adjacent;
    double msAdjacent = runTest(adjacent);
    std::printf("[adjacent, same cache line]       time: %8.2f ms\n", msAdjacent);

    PaddedCounters padded;
    double msPadded = runTest(padded);
    std::printf("[alignas(64), separate lines]     time: %8.2f ms\n", msPadded);

    if (msPadded > 0.0) {
        std::printf("\nSpeedup from eliminating false sharing: %.2fx\n", msAdjacent / msPadded);
    }

    return 0;
}

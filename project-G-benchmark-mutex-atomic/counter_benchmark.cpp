// Project G.1 -- Benchmark: a counter protected by std::mutex versus a
// std::atomic<long long> counter, both under real contention.
//
// N threads increment the same shared counter M times each, first always
// going through a mutex, then with an atomic fetch_add(). The program
// prints the wall-clock time of both versions and verifies that the final
// result is correct in both cases (no lost updates), something a "naked"
// version without synchronization would not guarantee (see Module 0).
//
// Build:
//   g++ -std=c++20 -O2 -pthread counter_benchmark.cpp -o counter_benchmark

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

// ---------------------------------------------------------------------
// std::mutex version
// ---------------------------------------------------------------------
static long long mutexCounter = 0;
static std::mutex counterMutex;

void incrementWithMutex(int incrementsPerThread) {
    for (int i = 0; i < incrementsPerThread; ++i) {
        std::lock_guard<std::mutex> lock(counterMutex);
        ++mutexCounter;
    }
}

// ---------------------------------------------------------------------
// std::atomic version (memory_order_seq_cst by default: the safest
// choice, discussed in this module's second article)
// ---------------------------------------------------------------------
static std::atomic<long long> atomicCounter{0};

void incrementWithAtomic(int incrementsPerThread) {
    for (int i = 0; i < incrementsPerThread; ++i) {
        atomicCounter.fetch_add(1, std::memory_order_seq_cst);
    }
}

template <typename Function>
double runBenchmark(Function work, int numThreads, int incrementsPerThread) {
    std::vector<std::thread> threads;
    threads.reserve(numThreads);

    auto start = std::chrono::steady_clock::now();

    for (int t = 0; t < numThreads; ++t) {
        threads.emplace_back(work, incrementsPerThread);
    }
    for (auto &th : threads) {
        th.join();
    }

    auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

int main() {
    unsigned int hw = std::thread::hardware_concurrency();
    int numThreads = (hw >= 2) ? static_cast<int>(hw) : 4;
    const int incrementsPerThread = 5'000'000;
    const long long expected = static_cast<long long>(numThreads) * incrementsPerThread;

    std::printf("=== Project G.1 - Benchmark mutex vs atomic ===\n");
    std::printf("hardware_concurrency() detected: %u -> using %d threads\n", hw, numThreads);
    std::printf("Increments per thread: %d (expected total: %lld)\n\n", incrementsPerThread, expected);

    double msMutex = runBenchmark(incrementWithMutex, numThreads, incrementsPerThread);
    std::printf("[mutex]  time: %8.2f ms   final counter: %lld   %s\n",
                msMutex, mutexCounter, (mutexCounter == expected ? "(correct)" : "(WRONG!)"));

    double msAtomic = runBenchmark(incrementWithAtomic, numThreads, incrementsPerThread);
    std::printf("[atomic] time: %8.2f ms   final counter: %lld   %s\n",
                msAtomic, atomicCounter.load(), (atomicCounter.load() == expected ? "(correct)" : "(WRONG!)"));

    if (msAtomic > 0.0) {
        std::printf("\nmutex/atomic ratio: %.2fx\n", msMutex / msAtomic);
    }

    return 0;
}

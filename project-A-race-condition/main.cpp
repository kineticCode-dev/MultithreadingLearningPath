// Project A - Race condition demo (std::thread, no Qt)
// Module 0 - Foundations of multithreading
//
// Demonstrates a lost-update race condition on a shared counter, and how
// std::mutex + std::lock_guard fixes it. Build in Debug (-O0) to make the
// race far more likely to show up; in a Release build the compiler is
// legally allowed to hide the bug by keeping the counter in a register.

#include <iostream>
#include <thread>
#include <vector>
#include <mutex>

constexpr int THREAD_COUNT = 8;
constexpr int INCREMENTS_PER_THREAD = 1'000'000;

// Unprotected shared counter: every thread races on the same memory
// location with no synchronization at all. This is a data race, which is
// undefined behavior in the C++ standard.
long long unprotectedCounter = 0;

void incrementUnprotected() {
    for (int i = 0; i < INCREMENTS_PER_THREAD; ++i) {
        unprotectedCounter++;   // <-- race condition here
    }
}

// Protected counter: std::lock_guard acquires the mutex in its constructor
// and releases it in its destructor (RAII), so the critical section below
// is always executed by one thread at a time.
long long protectedCounter = 0;
std::mutex counterMutex;

void incrementWithMutex() {
    for (int i = 0; i < INCREMENTS_PER_THREAD; ++i) {
        std::lock_guard<std::mutex> lock(counterMutex);
        protectedCounter++;
    }
}

int main() {
    const long long expected = static_cast<long long>(THREAD_COUNT) * INCREMENTS_PER_THREAD;

    std::cout << "Expected final value in both cases: " << expected << "\n\n";

    {
        std::vector<std::thread> threads;
        for (int i = 0; i < THREAD_COUNT; ++i)
            threads.emplace_back(incrementUnprotected);
        for (auto& t : threads)
            t.join();

        std::cout << "[WITHOUT mutex]  final counter = " << unprotectedCounter << "\n";
    }

    {
        std::vector<std::thread> threads;
        for (int i = 0; i < THREAD_COUNT; ++i)
            threads.emplace_back(incrementWithMutex);
        for (auto& t : threads)
            t.join();

        std::cout << "[WITH mutex]     final counter = " << protectedCounter << "\n";
    }

    return 0;
}

# Multithreading in C++ with Qt — Source Code Repository

This repository collects the reference source code for the *Multithreading in C++ with Qt* blog course. Each `project-*` folder is a standalone CMake project matching one of the guided projects from the course articles.

The code, variable names, and comments are in English throughout, regardless of which language you're reading the accompanying article in.

## Requirements

- A C++17 compiler (GCC, Clang, or MSVC)
- CMake >= 3.16
- Qt 6, Widgets component (for the projects that need it — see below)

## Projects

Projects are listed in the order they appear in the course.

### `project-A-race-condition` — Module 0

Plain C++ standard library, no Qt dependency. Demonstrates a lost-update race condition on a shared counter incremented from 8 threads, and how `std::mutex` + `std::lock_guard` fixes it.

```bash
cd project-A-race-condition
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/race_condition_demo
```

Build in Debug to make the race far more likely to manifest — in a Release build the compiler is legally allowed to hide the bug by keeping the counter in a register for the whole loop.

### `project-B-ui-freeze` — Module 0

A small Qt Widgets window with a visual "heartbeat" that ticks every 100 ms. Pressing the button runs a deliberately slow prime-counting computation directly on the GUI thread, freezing the whole window until it's done — the demonstration that motivates the entire course.

```bash
cd project-B-ui-freeze
cmake -S . -B build
cmake --build build
./build/ui_freeze_demo
```

### `project-C-worker-thread` — Module 1

Qt Widgets application built around the recommended worker-object + `moveToThread()` pattern. A `PrimeCalculator` worker counts primes up to a configurable limit on a genuine background `QThread`, communicating with the GUI thread only through queued signals and slots — the GUI stays responsive throughout, unlike `project-B-ui-freeze`.

```bash
cd project-C-worker-thread
cmake -S . -B build
cmake --build build
./build/worker_thread_demo
```

### `project-D-producer-consumer` — Module 2

Classic bounded-buffer producer/consumer, implemented with `QMutex` + `QWaitCondition` around a shared ring buffer. A producer thread and a consumer thread run concurrently, coordinating through the buffer's not-full/not-empty conditions without polling or busy-waiting.

```bash
cd project-D-producer-consumer
cmake -S . -B build
cmake --build build
./build/producer_consumer_demo
```

### `project-E-image-batch` — Module 3

Qt Widgets + Qt Concurrent application that generates 200 synthetic noisy images, blurs all of them in parallel with `QtConcurrent::mapped()`, and reports progress through a `QFutureWatcher<QImage>` — including a working Cancel button — while the GUI stays fully responsive. Requires the Qt `Concurrent` module in addition to `Widgets`.

```bash
cd project-E-image-batch
cmake -S . -B build
cmake --build build
./build/image_batch_demo
```

### `project-F-worker-lifecycle` — Module 4

Qt Widgets application with a persistent worker running a full lifecycle: Start, Pause, Resume, Stop. Demonstrates cooperative cancellation with `std::atomic<bool>`, pause/resume with `QMutex` + `QWaitCondition`, and two variants of `QMetaObject::invokeMethod` (fire-and-forget `Qt::QueuedConnection` and a blocking call with `Q_RETURN_ARG`). The article includes the story of a real deadlock hit and fixed while building this project — a `BlockingQueuedConnection`-style mistake around pause/resume that is worth reading even if you never write this exact bug yourself.

```bash
cd project-F-worker-lifecycle
cmake -S . -B build
cmake --build build
./build/worker_lifecycle_demo
```

More projects will be added here as the corresponding modules of the course are published.

## License

Source code provided for educational purposes, to accompany the *Multithreading in C++ with Qt* article series.

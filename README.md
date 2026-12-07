# C++ Concurrency Study

Exercises in modern C++ (C++23) concurrency, organised by chapter, following *C++ Concurrency in Action* (Anthony Williams).

## Contents

| Target | File | What it covers |
|---|---|---|
| `race` | `main.cpp` | A data race on purpose: two threads increment a shared counter with no synchronisation |
| `scoped_thread` | `ch2/scoped_thread.cpp`, `ch2/scoped_thread.h` | RAII wrapper that joins a `std::thread` when it goes out of scope |
| `parallel_accumulate` | `ch2/parallel_accumulate.cpp` | A parallel version of `std::accumulate` that splits the range into blocks |
| `threadsafe_stack` | `ch3/threadsafe_stack.cpp` | A stack protected by a mutex |
| `deadlock` | `ch3/deadlock.cpp` | Causing a deadlock with two account transfers, then fixing it |
| `hierarchical_mutex` | `ch3/hierarchical_mutex.cpp` | Checking lock order at runtime, so a wrong order fails straight away instead of deadlocking later |
| `threadsafe_queue` | `ch4/threadsafe_queue.cpp` | A blocking queue built on a condition variable |
| `mutex` | `ch4/mutex.cpp` | A spinlock mutex built on `std::atomic_flag`, with acquire/release explained and a test |
| `threadpool` | `threadpool.cpp` | A simple fixed-size thread pool |

## Build

Needs CMake 3.28+ and a C++23 compiler (GCC 14+ / Clang 18+).

    cmake -S . -B build && cmake --build build
    ./build/threadpool

Add `-DTSAN=ON` to build with ThreadSanitizer, e.g. to catch the race in `./build/race`.

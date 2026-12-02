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
| `threadpool` | `threadpool.cpp` | A simple thread pool built on the thread-safe queue |

## Requirements

- CMake 3.28 or newer
- A compiler with C++23 support (it needs `<print>`), e.g. GCC 14+ or Clang 18+

## Building

```bash
cmake -S . -B build
cmake --build build
```

Run any exercise from the `build` directory, for example:

```bash
./build/threadpool
```

### ThreadSanitizer

To build with ThreadSanitizer, which detects data races (try it on the `race` target):

```bash
cmake -S . -B build-tsan -DTSAN=ON
cmake --build build-tsan
./build-tsan/race
```

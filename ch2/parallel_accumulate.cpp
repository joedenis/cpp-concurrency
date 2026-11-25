// parallel version of std::accumulate
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <numeric>
#include <thread>
#include <vector>

#include "scoped_thread.h"

// forward_iterator: we traverse the range more than once (distance, then the blocks)
// and several threads read through copies of iterators into the same range
template<std::forward_iterator Iterator, typename T>
T parallel_accumulate(Iterator first, Iterator last, T init) {
    // signed type for iterator distances: what std::distance returns and std::next takes
    using diff_t = std::iter_difference_t<Iterator>;

    const diff_t gap = std::distance(first, last);
    if (gap == 0) { return init; }

    // at least 25 elements per thread, so small ranges don't spin up pointless threads
    const diff_t min_per_thread = 25;
    const diff_t number_of_blocks = (gap + min_per_thread - 1) / min_per_thread;  // round up

    // hardware_concurrency returns unsigned int; convert once, explicitly
    diff_t architecture = static_cast<diff_t>(std::thread::hardware_concurrency());
    if (architecture == 0) { architecture = 2; }  // fallback if the count is unknown

    const diff_t thread_count = std::min(number_of_blocks, architecture);
    const diff_t block_size = gap / thread_count;

    // one slot per thread; each thread writes only its own slot, so no locking needed
    std::vector<T> results(static_cast<std::size_t>(thread_count));

    {
        // ScopedThread joins in its destructor, so the threads are joined at the end of this
        // scope, and also if an exception is thrown while we're still starting threads.
        // vector can hold it because it's movable (noexcept move ctor), even though it can't be copied
        std::vector<ScopedThread> threads;
        threads.reserve(static_cast<std::size_t>(thread_count - 1));

        Iterator block_start = first;
        for (diff_t i = 0; i < thread_count - 1; ++i) {
            Iterator block_end = std::next(block_start, block_size);
            T& slot = results[static_cast<std::size_t>(i)];
            // capture the iterators by value: they change on the next loop iteration
            // the ScopedThread constructor is explicit and takes a std::thread,
            // so build the std::thread first and emplace_back constructs ScopedThread from it
            threads.emplace_back(std::thread([block_start, block_end, &slot] {
                slot = std::accumulate(block_start, block_end, T{});
            }));
            block_start = block_end;
        }

        // main thread takes the last block, including any remainder
        results.back() = std::accumulate(block_start, last, T{});
    }  // all threads joined here

    // add init exactly once
    return std::accumulate(results.begin(), results.end(), init);
}

int main() {
    std::vector<long long> v(1'000'000);
    std::iota(v.begin(), v.end(), 1);  // 1, 2, ..., 1'000'000

    const long long expected = std::accumulate(v.begin(), v.end(), 0LL);
    const long long got = parallel_accumulate(v.begin(), v.end(), 0LL);

    std::cout << "expected: " << expected << '\n'
              << "parallel: " << got << '\n'
              << (expected == got ? "OK" : "MISMATCH") << std::endl;

    // edge cases: empty range and a range smaller than one block
    std::vector<int> empty;
    std::vector<int> small{1, 2, 3};
    std::cout << "empty: " << parallel_accumulate(empty.begin(), empty.end(), 10) << '\n'
              << "small: " << parallel_accumulate(small.begin(), small.end(), 10) << std::endl;
}

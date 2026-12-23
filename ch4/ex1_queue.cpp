#include "threadsafe_queue.h"
#include <atomic>
#include <cassert>
#include <thread>
#include <vector>


int main() {
    /* Test: 4 producers each push 0–99,999, then the main thread calls close().
     * 4 consumers loop on wait_and_pop() until they get nullopt.
     * Check that the total count and the sum are correct.    */

    std::queue<int> q;
    threadsafe_queue<int> q_threadsafe(q);
    // threadsafe_queue<int> q_threadsafe;  also good

    constexpr int no_producers = 4;
    constexpr int no_consumers = 4;
    constexpr int items_per_producer = 100000;


    // to prevent a data race on count and sum from various threads we make them atomic.
    std::atomic<int> count{0};
    std::atomic<long long> sum{0};


    std::vector<std::jthread> producers; // empty vector as the emplace back will create inplace
    std::vector<std::jthread> consumers; // empty vector as the emplace back will create inplace
    producers.reserve(no_producers);
    consumers.reserve(no_consumers);


    for (int i = 0; i < no_producers; ++i) {
        producers.emplace_back([&q_threadsafe]() {
            for (int j = 0; j < items_per_producer; ++j ) {
                q_threadsafe.push(j);
            }
        });

        consumers.emplace_back([&q_threadsafe, &count, &sum]() {
            // std::optional<int> test = q_threadsafe.wait_and_pop();

            int local_count = 0;
            long long local_sum = 0;
            while (auto value = q_threadsafe.wait_and_pop()) {
                ++local_count;
                local_sum += *value; //thats how we get the int out of the optional<int>
            }
            count += local_count;
            sum += local_sum;
        });
    }

    producers.clear();
    q_threadsafe.close(); // remaining items popped nullopt;
    consumers.clear();

    assert(count == no_producers * items_per_producer);
    assert(sum  == no_producers * static_cast<long long>(items_per_producer) * (items_per_producer - 1) / 2);

}
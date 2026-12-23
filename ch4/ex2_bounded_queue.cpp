#include "bounded_queue.h"
#include <thread>
#include <cassert>
#include <iostream>


int main() {
    /*
     * test: a fast producer and a
     * slow consumer
     */
    constexpr int N = 100'000;

    bounded_queue<int> q(1024);

    long long sum_items = 0LL;
    int items_popped = 0;
    std::size_t highest_count = 0;

    {
        std::jthread producer([&q]() {
            for (int i = 0; i < N; ++i) {
                q.push(i);
            }
            q.close();
        });

        std::jthread consumer([&sum_items, &q, &items_popped, &highest_count]() {
            while (auto item = q.wait_and_pop()) {

                sum_items += *item;
                ++items_popped;
                std::this_thread::sleep_for(std::chrono::microseconds(1));   // pretend to process the item
                highest_count = std::max(highest_count, q.size());

            }
        });
    } // both threads join here before we do the asserts raii

    std::cout << "popped " << items_popped
                  << ", sum " << sum_items
                  << ", high-water " << highest_count << '\n';
    assert(highest_count <= 1024);
    assert(items_popped == N);
    assert(sum_items == static_cast<long long>(N) * (N - 1) / 2);
}
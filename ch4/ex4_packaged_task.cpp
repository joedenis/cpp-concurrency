#include "threadsafe_queue.h"
#include "pricing.h"
#include <vector>
#include <iostream>
#include <future>
#include <algorithm>
#include <thread>


int main() {

    const unsigned n_workers = std::max(1u, std::thread::hardware_concurrency());

    auto book = make_book();
    double serial_total = 0.0, queue_total = 0.0;

    const double serial_ms = time_ms([&] {
        for (const auto& o : book) serial_total += price_option(o, 1'000'000);
    } );

    const double queue_ms = time_ms([&] {
        threadsafe_queue<std::packaged_task<double()>>  queue;  //declared first, destroyed last after the workers have joined

        std::vector<std::jthread> consumers;
        for (unsigned int i = 0; i < n_workers; ++i) {
            consumers.emplace_back([&queue] {
            while (auto t = queue.wait_and_pop()) (*t)();  } );
        }


        std::vector<std::future<double>> futures; // to hold our receipt for the final prices of each option

        for (const auto& o : book) {
            std::packaged_task<double()> task([&o]{ return price_option(o, 1'000'000); });
            futures.push_back(task.get_future());
            queue.push(std::move(task));

        }
        queue.close();

        for ( auto& f : futures)
        queue_total += f.get();  // collect
    }); // join the worker

    std::cout << "cores:  " << n_workers << '\n'
          << "serial: " << serial_ms << " ms, total " << serial_total << '\n'
          << "threadpool (" << n_workers << " workers): " << queue_ms  << " ms, total " << queue_total  << '\n'
          << "speed-up: " << serial_ms / queue_ms << "x\n";

}

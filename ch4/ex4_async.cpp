#include "pricing.h"
#include <future>
#include <vector>
#include <iostream>
#include <thread>

int main() {

    auto book = make_book(); //our 16 options
    double serial_total = 0.0, async_total = 0.0;

    const double serial_ms = time_ms([&] {
        for (const auto& o : book) serial_total += price_option(o, 1'000'000);
    } );

    const double async_ms = time_ms([&] {
        std::vector<std::future<double>> futures; // to hold our receipt for the final prices of each option

        for (const auto& o : book) //launch the futures
            futures.push_back(std::async(std::launch::async, price_option, std::cref(o), 1'000'000));
        for ( auto& f : futures)
            async_total += f.get();  // collect
    });

    // on 4 cores and 16 futures we would expect slightly under 4x speed up
    std::cout << "cores:  " << std::thread::hardware_concurrency() << '\n'
          << "serial: " << serial_ms << " ms, total " << serial_total << '\n'
          << "async:  " << async_ms  << " ms, total " << async_total  << '\n'
          << "speed-up: " << serial_ms / async_ms << "x\n";


    std::cout << "testing what happens with negative volatility is there an error?" << '\n';

    auto new_book = book;
    new_book[0].vol = -0.2;

    double total_new = 0;
    int failed = 0;
    std::vector<std::future<double>> futures_new;
    for (const auto& o : new_book) //launch the futures
            futures_new.push_back(std::async(std::launch::async, price_option, std::cref(o), 1'000'000));
    for ( auto& f : futures_new) {
        try {
             total_new += f.get();  //
        } catch (const std::invalid_argument& e) {
                    std::cerr << "pricing failed: " << e.what() << '\n';
                    ++failed;
        }

    }

    std::cout << "priced "  << futures_new.size() - failed << " of " << futures_new.size()
    << " total " << total_new <<'\n';

}
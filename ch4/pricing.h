//
// Created by joe on 23/12/2026.
//

#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

struct Option {
    double spot, strike, vol, expiry, rate;   // expiry in years
    std::uint64_t seed;                        // each option has its own RNG stream
};

// European call, Deliberately slow Monte Carlo under Geometric Brownian Motion.
inline double price_option(const Option& o, int paths = 1'000'000) {
    if (o.vol <= 0.0) throw std::invalid_argument("volatility must be positive");
    std::mt19937_64 rng(o.seed);               // local RNG: no shared state, no data race
    std::normal_distribution<double> z(0.0, 1.0);
    const double drift = (o.rate - 0.5 * o.vol * o.vol) * o.expiry;
    const double diff  = o.vol * std::sqrt(o.expiry);
    double sum = 0.0;
    for (int i = 0; i < paths; ++i)
        sum += std::max(o.spot * std::exp(drift + diff * z(rng)) - o.strike, 0.0);
    return std::exp(-o.rate * o.expiry) * sum / paths;
}

inline std::vector<Option> make_book(int n = 16) {
    std::vector<Option> book;
    for (int i = 0; i < n; ++i)
        book.push_back({100.0, 80.0 + 2.5 * i, 0.03, 0.2, 1.0, std::uint64_t(i)});
    return book;
}

template <class F>
double time_ms(F&& f) {
    //f is a callable say a lambda
    auto t0 = std::chrono::steady_clock::now();
    std::forward<F>(f)();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
// writing my first cpp program here
// write a Scoped Thread Class
#include "scoped_thread.h"
#include <thread>
#include <stdexcept>
#include <iostream>
#include <chrono>



int main() {

    int data = 100;

    auto work = [&data](int a) {
        if (a == 3) {
            std::this_thread::sleep_for(std::chrono::seconds(10));
        }
        std::cout << data + a << std::endl;
    };

    std::thread t1(work, 3);

    ScopedThread st1(std::move(t1));
    ScopedThread st2{std::thread(work, 5)};

    try {
        //std::thread t2();  // is declaring a function,  brackets means function.
        std::thread t2{};
        // passing an empty thread with no function to ScopedThread
        ScopedThread st3(std::thread {});
    }
    catch (const std::logic_error& e) {
        std::cout << e.what() << std::endl;
    }

    st1 = std::move(st2);

}
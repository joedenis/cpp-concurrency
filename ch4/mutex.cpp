/* implementing a non-reentrant spinlock built on atomic_flag, acquire/release, and a test
 *
 * non-reentrant -> if the same thread calls lock twice it spins forever in a deadlock.
 *                      there's only one std::atomic_flag here.  reentrant you can lock twice then have to unlock twice
 *
*/


#include <thread>
#include <latch>
#include <atomic>
#include <iostream>
#include <cassert>
#include <vector>


class mutex {
    // this is a blocking version (implemented as a spinlock, other wait() is described below)
    // in a non blocking version you check if the flag is owned by another thread once
    // std::mutex mtx.lock() // is the blocking
    //              mtx.try_lock() // is the non blocking

    // in std::mutex, thread that locks must do the unlock, otherwise its undefined behaviour


    // mutex can also be achieved by disabling the interrupt mechanism, ARM is controlled in bit in status register.
public:
    void lock() {
        while (_flag.test_and_set(std::memory_order_acquire)) {
            /*
             * how to spin if we don't have the lock
             * 1.  hardware _mm_pause()  PAUSE assembly instruction no CPU pipeline flush
             *      lock open quickly in nanoseconds. CPU bound. If you have more threads than cores its a problem as OS is scheduling
             *
             * 2.   std::this_thread::yield()  tells the OS scheduler, put me in queue i'm ready to run. good if there's more threads than cores
             *      are we CPU bound or I/O bound .  I/O bound there'll always be a thread for the OS to schedule in front of us
             * 3.   _flag.wait(true)  futex tells the os scheduler to put me to sleep until notify_one() wakes me up. so 100% CPU freed
             *
             *      sometimes we do a mix of 1. and 3.  because the wait() has an upfront setup cost.

             */

            std::this_thread::yield();
        }
    }


    void unlock() {
        _flag.clear(std::memory_order_release);  // release is used to publish
    }

private:
    std::atomic_flag _flag; // c++20 default constructed.  ATOMIC_FLAG_INIT is deprecated
    // guaranteed lock free on every platform, initialised to clear (false)


};

/* Illustration only,  not called from main. The following lines show why we need acquire release
 * The release in unlock() publishes shared_number = 42,  assuming threadA gets the lock first
 */
mutex lock;
int shared_number = 0;

void threadA() {
// updates the value
    lock.lock();
    shared_number = 42;
    lock.unlock();    // release is used to publish the data we have written; the change in the shared_number
}

void threadB() {
    // reads the new value
    lock.lock();
    assert(shared_number == 42);
    lock.unlock();
}


int main() {

    // no undefined behaviour here unlike in std::mutex, separate threads locking and unlocking the mutex
    mutex m_bad;
    std::latch locked{1}; // single use downwards counter
    std::jthread a([&m_bad, &locked]() { m_bad.lock(); locked.count_down(); });
    std::jthread b( [&m_bad, &locked]() { locked.wait(); m_bad.unlock();  } );

    // create a use case for the lock

    mutex m;
    std::atomic<size_t> resource{0};
    size_t read = 0;

    constexpr size_t no_producers = 10;
    constexpr size_t increments_per_producer = 100000;

    auto add_to_resource = [&m, &resource] {
        m.lock();
        for (size_t i = 0; i < increments_per_producer; ++i) ++resource;
        m.unlock();
    };

    std::vector<std::jthread> producers;
    producers.reserve(no_producers);

    for (size_t i = 0; i < no_producers; ++i) {
        producers.emplace_back(add_to_resource);
    }

    std::jthread reader([&m, &resource, &read] {
        std::cout << "initial read " << resource << std::endl;
        m.lock();
        read = resource;
        m.unlock();
    });

    producers.clear();
    reader.join();

    // reader can only get in once a producer finishes so multiples of 100000
    assert(read % increments_per_producer == 0);

}
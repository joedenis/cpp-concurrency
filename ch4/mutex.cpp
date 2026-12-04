/* implementing a mutex
 *
 * 1.  is the mutex reentrant spinlock? if the same thread calls lock twice it spins forever in a deadlock.
 *     there's only one std::atomic_flag here
 *
 *2.  threadsafety and memory orders.
 *3.  write tests.  using std::threads.
*/


#include <thread>
#include <atomic>
#include <iostream>
#include <cassert>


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
             *      lock open quickly in nanoseconds. CPU bound. If you hvae more threads than cores its a problem as OS is scheduling
             *
             * 2.   std::this_thread::yield()  tells the OS scheduler, put me in queue i'm ready to run. good if there;s more threads than cores
             *      are we CPU bound or I/O bound .  I/O bound there'll always be a thread for the OS to schedule in front of us
             * 3.   flag_.wait(true)  futex tells the os scheduler to put me to sleep until notify_one() wakes me up. so 100% CPU freed
             *
             *      sometimes we do a mix of 1. and 3.  beccause the wait() has an upfront setup cost.

             */

            std::this_thread::yield();
        }
    }


    void unlock() {
        _flag.clear(std::memory_order_release);  // release is used to publish
    }

private:
    std::atomic_flag _flag = ATOMIC_FLAG_INIT;
    // guaranteed lock free on every platform, initialised to clear (false) ATOMIC_FLAG_INIT deprecated in c++20


};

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
    std::latch locked{1}; // single use downwards couner
    std::jthread a([&m_bad]() { m_bad.lock(); locked.count_down(); });
    std::jthread b( [&m_bad]() { locked.wait(); m_bad.unlock();  } );


}
// ScopedThread: owns a std::thread and joins it in the destructor (C++ Concurrency in Action, ch2)
#pragma once

#include <stdexcept>
#include <thread>
#include <utility>

class ScopedThread {
    // always holds a joinable thread
    private:
        std::thread j;

    public:
        // constructor with an initialisation list
        // initialise t,  if its a temporary t is done directly (no move copy elision)  then do a steal
    // always explicit on single argument constructors
        explicit ScopedThread(std::thread t) : j(std::move(t)) {

            // by construction we want the thread to be joinable from the start, if it isn't we are not interested.
            if (!(j.joinable())){
                //throw an error here
                throw std::logic_error("No thread");
            }
        }
        ~ScopedThread() {
            if (j.joinable()) {  //a moved-from ScopedThread holds an empty thread
                                // without this check we’d call join on an empty thread
                j.join();
            }
        }
        ScopedThread(ScopedThread&& other) noexcept: j(std::move(other.j)) {
        }

        // move assignment.  what do we need the receiver to be
        ScopedThread& operator=(ScopedThread&& other) noexcept {
            if (this == &other) {
                return *this;
            }
            if (j.joinable()) {
                j.join();
            }
            // we can only move into j if j is not joinable,
            //std::thread’s move assignment terminates if j is joinable, j must be empty here and not joinable.
            j = std::move(other.j);
            return *this;
        }

        //delete copy constructor and delete the copy assignment
        ScopedThread(const ScopedThread&) = delete;
        ScopedThread& operator=(const ScopedThread&) = delete;

};

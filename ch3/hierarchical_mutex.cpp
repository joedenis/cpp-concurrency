//enforcing lock ordering at runtime so a violation fails immediately instead of deadlocking later.
#include <climits>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>

class hierarchical_mutex {

    private:
        unsigned long number;
        unsigned long previous_hierarchy_value = 0;
        std::mutex lck;
        inline static thread_local unsigned long this_thread_hierarchy_value = ULONG_MAX;

        // a thread may only lock a mutex with a lower value than the one it currently holds
        void check_for_hierarchy_violation() const {
            if (this_thread_hierarchy_value <= number)
                throw std::logic_error("invalid mutex hierarchy");
        }

        // called only once we own lck, so no other thread can touch previous_hierarchy_value
        void update_hierarchy_value() {
            previous_hierarchy_value = this_thread_hierarchy_value;
            this_thread_hierarchy_value = number;
        }

    public:
        explicit hierarchical_mutex(unsigned long _number) : number(_number) {}

        void lock() {
            check_for_hierarchy_violation();
            lck.lock();
            update_hierarchy_value();
        }

        void unlock() {
            // must unlock in reverse order of locking
            if (this_thread_hierarchy_value != number)
                throw std::logic_error("mutex hierarchy violated on unlock");
            this_thread_hierarchy_value = previous_hierarchy_value;  // restore before releasing
            lck.unlock();
        }

        bool try_lock() {
            check_for_hierarchy_violation();
            if (!lck.try_lock()) return false;
            update_hierarchy_value();
            return true;
        }
};

// the book's scenario
hierarchical_mutex high_level_mutex(10000);
hierarchical_mutex low_level_mutex(5000);
hierarchical_mutex other_mutex(100);

int do_low_level_stuff() { return 42; }

int low_level_func() {
    std::lock_guard<hierarchical_mutex> lk(low_level_mutex);    // 5000
    return do_low_level_stuff();
}

void high_level_stuff(int some_param) {
    std::cout << "thread_a: high_level_stuff(" << some_param << ")\n";
}

void high_level_func() {
    std::lock_guard<hierarchical_mutex> lk(high_level_mutex);   // 10000
    high_level_stuff(low_level_func());                         // then 5000: fine
}

void thread_a() {
    high_level_func();
    std::cout << "thread_a: 10000 -> 5000 succeeded\n";
}

void do_other_stuff() {}

void other_stuff() {
    high_level_func();      // tries to lock 10000 while holding 100: throws
    do_other_stuff();
}

void thread_b() {
    try {
        std::lock_guard<hierarchical_mutex> lk(other_mutex);    // 100
        other_stuff();
        std::cout << "thread_b: no exception (bug!)\n";
    } catch (const std::logic_error& e) {
        std::cout << "thread_b: 100 -> 10000 threw: " << e.what() << "\n";
    }
}

int main() {
    std::thread a(thread_a);
    a.join();
    std::thread b(thread_b);
    b.join();
}

//
// Created by joe on 25/11/2026.
//


/*
 * overheads ... everytime we create a thread we allocate memory 1-2MB for threads on heap,  and fill in thread id, registers in the thread control block
 *
 * Shared data... our thread would launch as copy on write the thread would end up blocking before it can be rescheduled.
 *this process could take many seconds
 *
 *
 *A threadpool does this before you need them. fully warmed up stack fully usable pages.  task agnostic.
 *thats the motivation and use case for threadpool
 *1) ask if you need to condition variable .  must deal with  spurious wake ups
 *thread safety. accessing moving tasks out of the q
 *sane default for number threads you launch up front.
 *
 *
 *
 * you could write a lockless queue but not in an interview where you have to write a threadpool
 *
 *
 * example usage shows how the logger is important
 */

#include <condition_variable>
#include <deque>
#include <functional>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>
#include <chrono>
#include <stdexcept>


class Logger {
    /*
     *          a1              a2      a3
     *logger << "text" <<  variable << ... << ...
     *
     *logger << "text" <<  variable << ... << ...
     *              b1      b2          b3
     *
     * if logger is cout,  cout is threadsafe from c++11 one call << is fine.
     * but three like above and an output call of <<
     * thats 3 calls to the logger or cout.
     * order of execution is a1, b1, a2, a3, b2, b3
     * give you unexpected results in your output
     *
     * have to mention to the interview that cout would be a problem so tell them how you would handle it.
     * we use the proxy design pattern,  as long as its alive it can monopolise the mutex.
     */


    struct LogProxy {
        std::unique_lock<std::mutex> lock;
        std::ostream& stream;

        template <typename T>
        LogProxy& operator<<(const T& v) {
            stream << v;
            return *this;
        }
        LogProxy& operator<<(std::ostream& (*manip)(std::ostream&)) {
            manip(stream);
            return *this;
        }
    };
    std::mutex m_;

public:
    LogProxy log() {
        return LogProxy{std::unique_lock<std::mutex> (m_), std::cerr};
    }
};


struct GlobalVars {
    // to prevent initialisation fiasco
    static Logger& logger() {
        static Logger instance;
        return instance;
    }
};

class ThreadPool {
public:
    explicit ThreadPool(size_t n_threads = 0) : stop_(false  /* we have upcoming tasks */) {
        if (n_threads == 0) {
            const unsigned int hw = std::thread::hardware_concurrency();
            // what type of tasks? CPU bound (cpu tasks)  dont create more threads than CPUs otherwise you create contention.  disk, network bound go above the number of cpus
            // operating through
            n_threads = (hw >= 3) ? hw - 1 : 2;
        }

        workers_.reserve(n_threads);
        for (size_t i = 0; i < n_threads; ++i) {
            workers_.emplace_back([this]() { thread_work(); });
        }

    }

    ~ThreadPool() {
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            stop_ = true; // mutex to protect shared resource.  could use atomic<bool>
        }
        queue_cv_.notify_all(); // wake up all the threads tasks are all done,  computational results have been stored
    }

    // std::packaged_tasks would be another fancy way of doing this.
    void enqueue(std::function<void()> f) {
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            // custom exception class that inherits a runtime error from would be better
            if (stop_) throw std::runtime_error("enqueue on stopped threadpool");
            tasks_.push_back(std::move(f));
        }
        queue_cv_.notify_one();
    }

private:
    void thread_work() {

        while (true) {
            std::function<void()> task;
            {
                std::unique_lock<std::mutex> lock(queue_mutex_);
                // tasks available or we should stop
                queue_cv_.wait(lock, [this]() { return stop_ || !tasks_.empty(); });

                if (stop_ && tasks_.empty()) return;

                task = std::move(tasks_.front());
                tasks_.pop_front();
            }
            try {
                task();
            } catch (...) {
                GlobalVars::logger().log() << "Task failed\n";
            }
        }
    }


    // IMPORTANT: Declaration Order. the destructor will call destruct in reverse order! there's dependency.

    bool stop_;                                 //  lives longest
    std::mutex queue_mutex_;                    //  Used by workers
    std::condition_variable queue_cv_;          // Used by workers
    std::deque<std::function<void()>> tasks_;   // we use deque as queue is really just a subset of the functionality of deque

    // workers depend on all above.
    // declared LAST -> Destroyed FIRST -> Joins safely.
    std::vector<std::jthread> workers_;
};




int main() {
    ThreadPool pool;
    auto num_tasks = 200;

    for (int i = 0; i < num_tasks; ++i) {
        pool.enqueue( [i] {
            GlobalVars::logger().log() << "Task " << i << " running on thread "
                                        << std::this_thread::get_id() << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));

        });

    }

    // destructor called here automatically drains queue and joins threads
    return 0;


}
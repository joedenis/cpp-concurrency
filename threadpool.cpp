/*
 * Thread pool
 *
 * Why: creating a thread is expensive. Each one needs
 *   - a stack allocated (and its pages faulted in the first time they're touched)
 *   - a kernel thread structure set up: thread id, saved registers, scheduling info
 *   - a trip through the scheduler before it actually runs
 * That's microseconds per thread, often more than the task itself takes.
 * A pool pays this once, up front: the threads are created at start-up,
 * their stacks are already warmed up, and they're reused for every task.
 * Tasks are type-erased as std::function<void()>, so the pool doesn't care what they do.
 *
 * Design points:
 *   1. Waiting for work: workers sleep on a condition variable. wait() can wake up
 *      spuriously, so it takes a predicate (stop_ || !tasks_.empty()) and re-checks it.
 *   2. Thread safety: a task is moved out of the queue while holding the lock,
 *      then run after the lock is released, so one long task doesn't block the others.
 *   3. Thread count: CPU-bound work wants about one thread per core
 *      (more just adds contention); I/O-bound work can use more, since threads spend
 *      time blocked. Default here: hardware_concurrency() - 1.
 *   4. Shutdown: the destructor sets stop_, wakes every worker, and they drain the
 *      remaining tasks before exiting. The jthreads join automatically.
 *   5. Exceptions: a task that throws is caught and logged, so the worker survives.
 *
 * Not covered: a lock-free queue. It would cut contention on the queue mutex,
 * but it is much harder to get right.
 *
 * The example in main() shows why the Logger exists: without it, output from
 * different tasks interleaves mid-line.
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
   * Problem: cout/cerr are thread-safe per call, but a line like
   *     cerr << "Task " << i << " on thread " << id;
   * is several separate calls. Two threads can interleave them: a1, b1, a2, b2, ...
   *
   * Fix (proxy pattern): log() locks the mutex and returns a LogProxy that owns the lock.
   *   - each << on the proxy writes to the stream and returns the same proxy,
   *     so the whole chain runs while holding the lock
   *   - the proxy is a temporary, so it is destroyed at the end of the statement (the ;)
   *     and its unique_lock unlocks the mutex then
   * Result: one statement = one uninterrupted line of output.
   *
   * Don't store the proxy (auto p = logger.log();): it holds the lock until p dies.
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
    explicit ThreadPool(size_t n_threads = 0) : stop_(false) {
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
            stop_ = true; //  could use atomic<bool>
        }
        queue_cv_.notify_all(); // wake up all the threads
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
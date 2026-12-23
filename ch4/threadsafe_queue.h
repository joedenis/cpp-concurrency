//
// Created by joe on 23/12/2026.
//

#pragma once
#include <condition_variable>
#include <mutex>
#include <optional>
#include <queue>

template <typename T>
class threadsafe_queue
{

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<T> queue_;
    bool closed_ = false;


public:
    threadsafe_queue() = default;
    explicit threadsafe_queue(std::queue<T> q) : queue_(std::move(q)) {}

    // destructor:  i think we just take the regular destructor.
    ~threadsafe_queue() = default;

    // copy constructor.  we have locks here so makes no sense to copy or move
    threadsafe_queue(const threadsafe_queue& other) = delete;
    threadsafe_queue& operator=(const threadsafe_queue& other) = delete;

    threadsafe_queue(threadsafe_queue && other ) = delete;
    threadsafe_queue& operator =(threadsafe_queue && other ) = delete;

    void push(T value) {
        {
            std::scoped_lock<std::mutex> lock(mutex_);
            queue_.push(std::move(value));
        }
        cv_.notify_one();
    }

    std::optional<T> try_pop() {
        std::scoped_lock<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            return std::nullopt;
        }
        std::optional<T> value = std::move(queue_.front());  // move as the q could hold unique_ptr, also move is cheap
        queue_.pop(); // pop the top off the queue.

        return value;
    }

    std::optional<T> wait_and_pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this]() { return closed_ || !queue_.empty(); });
        if (queue_.empty()) {
            return std::nullopt;
        }
        std::optional<T> value = std::move(queue_.front());  // move as the q could hold unique_ptr, also move is cheap
        queue_.pop(); // pop the top off the queue.

        return value;
    }

    void close() {
        // sets a closed_ flag under the lock and wakes all sleeping threads
        {
            std::scoped_lock<std::mutex> lock(mutex_);
            closed_ = true;
        }
        cv_.notify_all();
    }

    bool empty() const {

        std::scoped_lock<std::mutex> lock(mutex_);
        return queue_.empty();
    }
};
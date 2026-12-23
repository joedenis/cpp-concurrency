//
// Created by joe on 23/12/2026.
//

#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <vector>
#include <stdexcept>
#include <chrono>


template <typename T>
class bounded_queue
{
private:
    mutable std::mutex mutex_;
    std::condition_variable not_full_cv;  // producer wait on it
    std::condition_variable not_empty_cv;  // consumer waits

    std::size_t head_ = 0, tail_ = 0, count_= 0;
    std::vector<T> buffer_ ;        // alternative is to use an std::optional<T> because what if T has no default constructor, compile error
                                    // or T is expensive to build.
    bool closed_ = false;


public:
    explicit bounded_queue(std::size_t capacity) : buffer_(capacity) {
        // we've set the size of the vector and that would lead to a constructor being called on T
        if (capacity == 0) throw std::invalid_argument("capacity cannot be zero");
    }

    // destructor:  I think we just take the regular destructor.
    ~bounded_queue() = default;

    // holds a mutex and condition variable neither copyable of moveable
    bounded_queue(const bounded_queue& other) = delete;
    bounded_queue& operator=(const bounded_queue& other) = delete;
    bounded_queue(bounded_queue && other ) = delete;
    bounded_queue& operator =(bounded_queue && other ) = delete;

    bool push(T value) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            not_full_cv.wait(lock, [this]() { return closed_ ||  count_ < buffer_.size() ; });  // pred is true when to continue
            if (closed_) return false; // closed so no producer allowed to push?


            // push into the ring buffer
            buffer_[tail_] = std::move(value);
            tail_ = (tail_ + 1) % buffer_.size();  // the next location to write to;
            ++count_;

        }

        not_empty_cv.notify_one();
        return true;
    }

    bool try_push(T value) {
        {
            std::unique_lock<std::mutex> lock(mutex_);

            if (closed_ || count_ == buffer_.size() ) return false;

            // push into the ring buffer
            buffer_[tail_] = std::move(value);
            tail_ = (tail_ + 1) % buffer_.size();  // the next location to write to;
            ++count_;
        }
        not_empty_cv.notify_one();
        return true;
    }

    std::optional<T> try_pop() {
        std::optional<T> value;

        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (count_ == 0) {
                return std::nullopt;
            }
            // vector and we want to take it from the front somehow?
            value = std::move(buffer_[head_]);  // move as the q could hold unique_ptr, also move is cheap
            // buffer_[head_].reset(); //  the top off the queue if we had std::optional<T> in the buffer, otherwise leave it in there.
            head_ = (head_ + 1) % buffer_.size();
            --count_;
        }
        not_full_cv.notify_one();
        return value;
    }

    std::optional<T> wait_and_pop() {
        std::optional<T> value;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            not_empty_cv.wait(lock, [this]() { return closed_ || !(count_ == 0); });
            if (count_ == 0) {
                // buffer is closed now and no items remain.
                return std::nullopt;
            }
            value = std::move(buffer_[head_]);  // move as the q could hold unique_ptr, also move is cheap
            // buffer_[head_].reset(); // the top off the queue if we had std::optional<T> in the buffer, otherwise leave it in there.
            head_ = (head_ + 1) % buffer_.size();
            --count_;
        }
        not_full_cv.notify_one();
        return value;
    }

    template <class Rep, class Period>
    bool push_for(T value, std::chrono::duration<Rep, Period> timeout) {
        {
            std::unique_lock lock(mutex_);
            if (!not_full_cv.wait_for(lock, timeout, [this]{ return closed_ || count_ < buffer_.size(); }))
                // like  a normal wait, but once timeout is reach return whatever the pred is true or false.
                    return false;  // if the predicate is false ie full capacity
            if (closed_) return false;

            buffer_[tail_] = std::move(value);
            tail_ = (tail_ + 1) % buffer_.size();
            ++count_;
        }

        not_empty_cv.notify_one();
        return true;
    }

    void close() {
        // sets a closed_ flag under the lock and wakes all sleeping threads
        {
            std::scoped_lock<std::mutex> lock(mutex_);
            closed_ = true;
        }
        not_empty_cv.notify_all();
        not_full_cv.notify_all();
    }

    bool empty() const {
        std::scoped_lock<std::mutex> lock(mutex_);
        return count_ == 0;
    }

    std::size_t size() const {
        std::scoped_lock lock(mutex_);
        return count_;
    }
};

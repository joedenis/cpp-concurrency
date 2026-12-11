/*
 *
 *
 *
 */


#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>
#include <cassert>
#include <stdexcept>
#include <chrono>
#include <algorithm>
#include <iostream>

template <typename T>
class bounded_queue
{
private:
    mutable std::mutex mutex_;
    std::condition_variable not_full_cv;  // producer wait on it
    std::condition_variable not_empty_cv;  // consumer waits

    std::size_t head_ = 0, tail_ = 0, count_= 0;
    std::vector<T> buffer_ ;        // alternative is to use an std::optional<T> because what if T has no default constructor compile error
                                    // or T is expensive to build
    bool closed_ = false;


public:
    explicit bounded_queue(std::size_t capacity) : buffer_(capacity) {
        // we've set the size of the vector and that would lead to a constructor being called on T
        if (capacity == 0) throw std::invalid_argument("capacity cannot be zero");
    }

    // destructor:  I think we just take the regular destructor.
    ~bounded_queue() = default;

    // copy constructor.  we have locks here so makes no sense to copy or move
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


int main() {
/*
 * test: a fast producer and a
 * slow consumer (sleep 1 µs per item), capacity 1,024. Print the high-water mark of count and confirm it never goes over capacity.
 *
 * producer to push 0 , 999999 then call close
 *
 * conumer loon on wait_and_pop() until it gets the nulopt, sleep 1 micro second per item
 * record the largest size it sees.
 * assert count i 1000000 and the sum,  and the highwaterMark.
 *
 *
 *
 */
    constexpr int N = 100'000;

    bounded_queue<int> q(1024);

    long long sum_items = 0LL;
    int items_popped = 0;
    std::size_t highest_count = 0;

    {
        std::jthread producer([&q]() {
            for (int i = 0; i < N; ++i) {
                q.push(i);
            }
            q.close();
        });

        std::jthread consumer([&sum_items, &q, &items_popped, &highest_count]() {
            while (auto item = q.wait_and_pop()) {

                sum_items += *item;
                ++items_popped;
                std::this_thread::sleep_for(std::chrono::microseconds(1));   // pretend to process the item
                highest_count = std::max(highest_count, q.size());

            }
        });
    } // both threads join here before we do the asserts raii

    std::cout << "popped " << items_popped
                  << ", sum " << sum_items
                  << ", high-water " << highest_count << '\n';
    assert(highest_count <= 1024);
    assert(items_popped == N);
    assert(sum_items == static_cast<long long>(N) * (N - 1) / 2);


}
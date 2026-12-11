#include <condition_variable>
#include <mutex>
#include <queue>
#include <optional>
#include <thread>
#include <vector>
#include <atomic>
#include <cassert>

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



int main() {
    /* Test: 4 producers each push 0–99,999, then the main thread calls close().
     * 4 consumers loop on wait_and_pop() until they get nullopt.
     * Check that the total count and the sum are correct.    */

    std::queue<int> q;
    threadsafe_queue<int> q_threadsafe(q);
    // threadsafe_queue<int> q_threadsafe;  also good

    constexpr int no_producers = 4;
    constexpr int no_consumers = 4;
    constexpr int items_per_producer = 100000;


    // to prevent a data race on count and sum from various threads we make them atomic.
    std::atomic<int> count{0};
    std::atomic<long long> sum{0};


    std::vector<std::jthread> producers; // empty vector as the emplace back will create inplace
    std::vector<std::jthread> consumers; // empty vector as the emplace back will create inplace
    producers.reserve(no_producers);
    consumers.reserve(no_consumers);


    for (int i = 0; i < no_producers; ++i) {
        producers.emplace_back([&q_threadsafe]() {
            for (int j = 0; j < items_per_producer; ++j ) {
                q_threadsafe.push(j);
            }
        });

        consumers.emplace_back([&q_threadsafe, &count, &sum]() {
            // std::optional<int> test = q_threadsafe.wait_and_pop();

            int local_count = 0;
            long long local_sum = 0;
            while (auto value = q_threadsafe.wait_and_pop()) {
                ++local_count;
                local_sum += *value; //thats how we get the int out of the optional<int>
            }
            count += local_count;
            sum += local_sum;
        });
    }


    producers.clear();
    q_threadsafe.close(); // remaining items popped nullopt;
    consumers.clear();

    assert(count == no_producers * items_per_producer);
    assert(sum  == no_producers * static_cast<long long>(items_per_producer) * (items_per_producer - 1) / 2);


}
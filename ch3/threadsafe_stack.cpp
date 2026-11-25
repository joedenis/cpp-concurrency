#include <mutex>
#include <stack>
#include <memory>
#include <optional>
#include <thread>
#include <cassert>
#include <vector>


template<typename T>
class threadsafe_stack {
    // top() NO  looks at the top of the stack not here!
    // push()   puts an element onto the stack
    // pop()    removes an element from the stack
    // extend the current std::stack

private:
    std::stack<T> data;

    // mutable allows const functions say a read to still change the mutex.
    // const member functions still need to lock and unlock m
    mutable std::mutex m;
public:
    // we need a default constructor as declaring other constructors removes default implicit
    threadsafe_stack() = default;
    explicit threadsafe_stack(std::stack<T> stk) : data(std::move(stk)) {
    }

    // copy constructor data
    // member initialisation list, with a lambda function to return the value of data .
    // immediately invoked lambda expression.

    threadsafe_stack(const threadsafe_stack& other) : data([&] {
            std::lock_guard lock(other.m);  // source is locked
            return other.data;  // copy the data
        }())  // invoke the lambda
    {}

    threadsafe_stack& operator=(const threadsafe_stack&) = delete;
    // moves not declared on purpose.  by declaring copy constructor compiler. move would call copy constructor
    // slower but also safe

    void push (T x) {
        std::lock_guard lock(m); //todo have commented out the lock guard for the break it
        data.push(std::move(x)); // from the standard library
    }
    std::optional<T> try_pop() {
        std::lock_guard lock(m);
        if (data.empty()) return std::nullopt;
        // we are using the type as std::optional<T>
        // so that when we return it we match the function type so no cast takes extra time
        std::optional<T> res{std::move(data.top())};  // we use the braces to show its instantiation and not a function declaration.  Exception safety.  if it throw the stack is maintained.  type match 
        data.pop();
        return res;
    }

    std::shared_ptr<T> pop() {
        std::lock_guard lock(m);
        if (data.empty()) return nullptr;
        auto res = std::make_shared<T>(std::move(data.top()));  // exception safety again, if it throws we still have the stack
        data.pop();
        return res;
    }

    // todo write a public empty add a public empty()
    bool empty() const{
        std::lock_guard lock(m);
        return data.empty();
    }


};

// data race on the stack
template <typename T>
void add_to_stack_bad(std::stack<T>& stk) {
    for (int i = 0; i < 10000; ++i) {
        stk.push(static_cast<T>(i));
    }
}

template <typename T>
void add_to_stack_threadsafe(threadsafe_stack<T> & stk) {
    for (int i = 0; i < 10000; ++i) {
        stk.push(static_cast<T>(i));
    }
}

// creating a loop but there are mutex involved in the counts,  two threads might do a pop when its the 40,000 try
// around all shared data we need locks
// what happens if the stack is empty? the thread keeps going,  we can yield it and let the schedular choose another thread to run, or condition variable
template <typename T>
void pop_from_stack(threadsafe_stack<T>& stk, std::mutex& m, int& count, T& sum, int number_of_pops) {
    while (true) {
        {
            std::lock_guard lock(m); // lock m
            if (count >= number_of_pops) return;
        }   // destructor runs m unlocked

        if (auto res = stk.pop()) {
            std::lock_guard lock(m);
            sum += *res;
            ++count;
        }
        else {
            std::this_thread::yield();
        }
    }
}

// todo and write a consumer that does if (!s.empty()) s.pop(); this is not good !!!
template <typename T>
void pop_if_not_empty(threadsafe_stack<T>& stk) {
    if (!stk.empty()) {
        auto res = stk.pop();  // defining to stop unused result warning.
    }

}



int main() {

    // create 4 producer threads pushing 0 - 9,999 on the stack

    std::stack<int> my_stack;
    threadsafe_stack<int> stk {my_stack}; // builds a threadsafe_stack from a stack
    //threadsafe_stack<int> stk2;  // default constructor
    //threadsafe_stack<int> stk3(); //NOT an object. A function declaration return type threadsafe_stack<int>
    //threadsafe_stack<int> stk4{};  // same as default constructor curly braces

    const std::size_t number_of_producers = 4;

    std::mutex counter_mutex;
    int count = 0;
    const int number_of_pops = 40000;
    int sum = 0;

    std::vector<std::jthread> producers;
    std::vector<std::jthread> consumers;
    producers.reserve(number_of_producers); // allocating memory but nothing done to the vector.
    consumers.reserve(number_of_producers);

    // The consumers need to pop of 40,000 items.  Assert that the sum of the popped numbers is 199,980,000 count


    for (std::size_t i = 0; i < number_of_producers; ++i) {
        // producers.emplace_back(add_to_stack_threadsafe<int>, std::ref(stk));  // using the constructor of jthread
        producers.emplace_back([&stk](){ add_to_stack_threadsafe(stk); }); // using lambda
        consumers.emplace_back([&stk,&counter_mutex, &count, &sum, number_of_pops]()
                                    { pop_from_stack(stk, counter_mutex, count, sum, number_of_pops); });
    }

    producers.clear();   // join producers.  destroys each jthread in turn, main thread now waiting on each one
    consumers.clear();   // join consumers

    assert(count == number_of_pops);
    assert(sum == 199'980'000);

}
// trying to type out a scoped thread class

#include <stdexcept>
#include <thread>

class ScopedThreadJoe {
    private:

        std::thread j;

    public:
        explicit ScopedThreadJoe(std::thread t) : j(std::move(t)) {
            // only interested in threads that are joinable.
            if (!j.joinable()) {
                throw std::runtime_error("Not a valid thread");
            }
        }
        ~ScopedThreadJoe() {
            // this is out raii.  On the way out the destructor calls join
            if (j.joinable()) j.join();

        }


        // copy constructor and copy assignment. what do they each mean and how can we write them out.
        // this is thread ownership so we cannot copy or copy assign.  we must delete them.

        ScopedThreadJoe(const ScopedThreadJoe &other) = delete;             // type the brackets here first.
        ScopedThreadJoe& operator= (const ScopedThreadJoe &other) = delete;  // type the operator first


        ScopedThreadJoe(ScopedThreadJoe &&other) noexcept : j(std::move(other.j)) {}

        ScopedThreadJoe& operator= (ScopedThreadJoe&& other) noexcept {
            // need to check what the receiver state of that thread is

            if (&other == this) return *this;

            if (j.joinable()) j.join();
            j = std::move(other.j);

            return *this;
        }

};

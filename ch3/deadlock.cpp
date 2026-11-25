//
// Created by joe on 10/11/2026.
//

// Exercise 2 Causing a deadlock and fixing it.


#include <mutex>
#include <thread>
#include <cassert>

struct Account {
    std::mutex m;
    // a mutex is often associated with some shared data
    long long balance;

    Account(long long amount) : balance(amount) {};

};



//this transfer is deadlocked
void transferDeadlocked(Account& from, Account& to, long long amount) {
    std::lock_guard from_lock(from.m);
    std::lock_guard to_lock(to.m);
    if (from.balance < amount) {
        // balance can't happen
        return;
    }
    from.balance -= amount;
    to.balance += amount;

}

void transfer_one_deadlocked(Account& from, Account& to) {
    for (int i = 0; i < 1000000; ++i) {
        transferDeadlocked(from, to, 1.0);
    }
}


void transfer(Account& from, Account& to, long long amount) {
    if (&from == &to) return;  // avoid locking the same mutex twice in a thread, thats terminate

    std::scoped_lock lk(from.m, to.m);
    if (from.balance < amount) return;  // read under the lock transfer cant happen

    from.balance -= amount;
    to.balance += amount;

}


void transfer_one(Account& a, Account& b) {
    for (int i = 0; i < 1000000; ++i) {
        transfer(a, b, 1);
    }
}

int main() {

    // create 2 threads
    // std::thread one;
    // std::thread two;
    //

    Account a(500000);
    Account b(200000);

    const long long balance_before = a.balance + b.balance;

    std::jthread one([&a, &b](){ transfer_one(a, b); });
    std::jthread two([&a, &b](){ transfer_one(b, a); });

    one.join();
    two.join();

    assert(a.balance + b.balance == balance_before);

}
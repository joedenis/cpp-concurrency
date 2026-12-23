/*
 * Exercise 4: Option pricing three ways ★★★
Use a deliberately slow double price_option(const Option&), such as Monte Carlo with 1M paths, and a book of 16 options.
1.  std::async: fan out with std::launch::async, store the futures in a std::vector, sum with get(). Time it against a serial loop.
2.  std::packaged_task: one worker thread pops std::packaged_task<double()> from your Exercise 1 queue and runs them. The caller keeps the futures.
3.  std::promise: start a std::jthread per option that calls set_value, or set_exception(std::current_exception()) if it throws.
Then:
• Make one option throw (e.g. negative volatility). Show that the exception arrives in the calling thread from get(), in all three versions.
• Write std::async(std::launch::async, f); without keeping the future, in a loop of 4. Time it and explain why it's serial.
• Destroy a promise without setting it and catch the broken_promise error.
 *
 */




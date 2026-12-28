#include "algorithms/thread_pool.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <stdexcept>

using namespace packingsolver;

namespace
{

/**
 * Task that runs until 'end' is set, as an algorithm runs until it is
 * stopped.
 */
void wait_for_end(const std::atomic<bool>& end)
{
    while (!end)
        std::this_thread::yield();
}

}

TEST(ThreadPool, LastTaskThrows)
{
    // The last task runs in the calling thread: the other threads must still
    // be joined.
    std::atomic<bool> end(false);
    std::vector<std::function<void()>> tasks;
    tasks.push_back([&end]() { wait_for_end(end); });
    tasks.push_back([]() { throw std::runtime_error("last task"); });
    EXPECT_THROW(
            run(tasks, true, [&end]() { end = true; }),
            std::runtime_error);
}

TEST(ThreadPool, ThreadTaskThrows)
{
    std::atomic<bool> end(false);
    std::vector<std::function<void()>> tasks;
    tasks.push_back([]() { throw std::runtime_error("thread task"); });
    tasks.push_back([&end]() { wait_for_end(end); });
    EXPECT_THROW(
            run(tasks, true, [&end]() { end = true; }),
            std::runtime_error);
}

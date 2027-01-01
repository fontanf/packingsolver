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

TEST(MemoryMonitor, LimitReached)
{
    optimizationtools::Timer timer;
    std::atomic<Megabytes> maximum_memory_megabytes(0);
    std::atomic<bool> end(false);
    MemoryMonitor memory_monitor(1, timer, maximum_memory_megabytes, end);
    // It only ends if the memory monitor stops it.
    wait_for_end(end);
    EXPECT_GE(maximum_memory_megabytes, 1);
}

TEST(MemoryMonitor, LimitNotReached)
{
    optimizationtools::Timer timer;
    std::atomic<Megabytes> maximum_memory_megabytes(0);
    std::atomic<bool> end(false);
    {
        MemoryMonitor memory_monitor(1000000, timer, maximum_memory_megabytes, end);
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
    EXPECT_GT(maximum_memory_megabytes, 0);
    EXPECT_LT(maximum_memory_megabytes, 1000000);
    EXPECT_FALSE(end);
}

TEST(MemoryMonitor, NoLimit)
{
    optimizationtools::Timer timer;
    std::atomic<Megabytes> maximum_memory_megabytes(0);
    std::atomic<bool> end(false);
    {
        MemoryMonitor memory_monitor(0, timer, maximum_memory_megabytes, end);
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
    EXPECT_EQ(maximum_memory_megabytes, 0);
    EXPECT_FALSE(end);
}

/** The monitor doesn't wait for its next measure to end. */
TEST(MemoryMonitor, EndsImmediately)
{
    optimizationtools::Timer timer;
    std::atomic<Megabytes> maximum_memory_megabytes(0);
    std::atomic<bool> end(false);
    auto begin = std::chrono::steady_clock::now();
    {
        MemoryMonitor memory_monitor(1000000, timer, maximum_memory_megabytes, end);
    }
    EXPECT_LT(std::chrono::steady_clock::now() - begin, std::chrono::milliseconds(500));
    EXPECT_FALSE(end);
}

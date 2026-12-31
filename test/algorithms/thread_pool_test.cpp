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

namespace
{

/** Algorithm formatter with the methods used by the memory monitor. */
struct MemoryAlgorithmFormatter
{
    std::atomic<bool>& end_boolean() { return end; }

    void update_maximum_memory(Megabytes memory_megabytes)
    {
        maximum_memory_megabytes = (std::max)(
                maximum_memory_megabytes,
                memory_megabytes);
    }

    std::atomic<bool> end{false};

    Megabytes maximum_memory_megabytes = 0;
};

struct MemoryParameters
{
    optimizationtools::Timer timer;

    OptimizationMode optimization_mode = OptimizationMode::NotAnytime;

    Megabytes memory_limit_megabytes = 0;
};

}

TEST(ThreadPool, MemoryLimitReached)
{
    MemoryAlgorithmFormatter algorithm_formatter;
    MemoryParameters parameters;
    parameters.memory_limit_megabytes = 1;
    // The task only ends if the memory monitor stops it.
    run({[&algorithm_formatter]() { wait_for_end(algorithm_formatter.end); }},
            algorithm_formatter,
            parameters);
    EXPECT_GE(algorithm_formatter.maximum_memory_megabytes, parameters.memory_limit_megabytes);
}

TEST(ThreadPool, MemoryLimitNotReached)
{
    MemoryAlgorithmFormatter algorithm_formatter;
    MemoryParameters parameters;
    parameters.memory_limit_megabytes = 1000000;
    run({[]() { std::this_thread::sleep_for(std::chrono::milliseconds(1500)); }},
            algorithm_formatter,
            parameters);
    EXPECT_GT(algorithm_formatter.maximum_memory_megabytes, 0);
    EXPECT_LT(algorithm_formatter.maximum_memory_megabytes, parameters.memory_limit_megabytes);
    // The end boolean also stops what runs after the tasks (e.g. the
    // post-process).
    EXPECT_FALSE(algorithm_formatter.end);
}

TEST(ThreadPool, NoMemoryLimit)
{
    MemoryAlgorithmFormatter algorithm_formatter;
    MemoryParameters parameters;
    run({[]() { }}, algorithm_formatter, parameters);
    EXPECT_FALSE(algorithm_formatter.end);
    EXPECT_EQ(algorithm_formatter.maximum_memory_megabytes, 0);
}

TEST(ThreadPool, MemoryMonitorEndsWithTasks)
{
    MemoryAlgorithmFormatter algorithm_formatter;
    MemoryParameters parameters;
    parameters.memory_limit_megabytes = 1000000;
    auto begin = std::chrono::steady_clock::now();
    run({[]() { }}, algorithm_formatter, parameters);
    auto end = std::chrono::steady_clock::now();
    // The monitor doesn't wait for its next measure.
    EXPECT_LT(end - begin, std::chrono::milliseconds(500));
    EXPECT_FALSE(algorithm_formatter.end);
}

TEST(ThreadPool, TaskThrowsWithMemoryMonitor)
{
    MemoryAlgorithmFormatter algorithm_formatter;
    MemoryParameters parameters;
    parameters.memory_limit_megabytes = 1000000;
    EXPECT_THROW(
            run({[]() { throw std::runtime_error("task"); }},
                algorithm_formatter,
                parameters),
            std::runtime_error);
}

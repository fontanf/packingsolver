#pragma once

/**
 * This header provides three small, portable, C++14-only helpers shared by all
 * problem types:
 *
 * 1. 'wrapper'/'wrapper_impl': a template that wraps a plain function so that
 *    any exception it throws is caught and stored in a caller-supplied
 *    'std::exception_ptr' instead of propagating.
 *
 * 2. 'run': a task executor that runs tasks in parallel or sequentially.
 *
 * 3. 'current_memory_megabytes': a portable reader of the current resident set
 *    size (RSS) of the process, used to CAP memory usage at the existing
 *    cooperative stop checkpoints.
 *
 * All helpers are intentionally dependency-free (only the standard library and
 * platform headers) so they can be included from every 'src/<type>/optimize.cpp'.
 */

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

#include "packingsolver/algorithms/common.hpp"

namespace packingsolver
{

template<class F, F f> struct wrapper_impl;
template<class R, class... Args, R(*f)(Args...)>
struct wrapper_impl<R(*)(Args...), f>
{
    static void wrap(
            std::exception_ptr& exception_ptr,
            Args... args)
    {
        try {
            f(args...);
        } catch (...) {
            exception_ptr = std::current_exception();
        }
    }
};

template<class F, F f>
constexpr auto wrapper = wrapper_impl<F, f>::wrap;

/**
 * Run a set of independent tasks, spawning all of them concurrently.
 *
 * The tasks are assumed to be independent; the only shared state they touch
 * (the solution pool) is mutex-guarded by the caller. The callers wrap their
 * work with 'wrapper<>', which stores any exception into a per-task
 * 'std::exception_ptr'. An exception may still escape a task, e.g. from the
 * copy of the arguments of the wrapped function, before its 'try', when the
 * memory is exhausted: then, 'stop' is called, if provided, all the threads
 * are joined, and the exception is rethrown.
 *
 * If a thread can't be started (e.g. 'std::bad_alloc' or 'std::system_error'
 * when the memory is exhausted), 'stop' is called, if provided, to make the
 * tasks already started end early, then they are joined and the exception is
 * rethrown: destroying a joinable thread would terminate the program.
 */
inline void run(
        const std::vector<std::function<void()>>& tasks,
        bool parallel,
        const std::function<void()>& stop = nullptr)
{
    if (tasks.empty())
        return;

    if (!parallel) {
        for (const std::function<void()>& task: tasks)
            task();
        return;
    }

    // Exceptions escaping the tasks run in the threads.
    std::vector<std::exception_ptr> exception_ptrs(tasks.size() - 1);
    std::vector<std::thread> threads;
    threads.reserve(tasks.size() - 1);
    try {
        for (std::size_t task_pos = 0; task_pos < tasks.size() - 1; ++task_pos) {
            threads.push_back(std::thread([&tasks, &stop, &exception_ptrs, task_pos]()
            {
                try {
                    tasks[task_pos]();
                } catch (...) {
                    exception_ptrs[task_pos] = std::current_exception();
                    if (stop)
                        stop();
                }
            }));
        }
    } catch (...) {
        if (stop)
            stop();
        for (std::thread& thread: threads)
            thread.join();
        throw;
    }
    // The last task runs in the calling thread. If it throws, the other
    // threads must still be joined: destroying a joinable thread would
    // terminate the program.
    try {
        tasks.back()();
    } catch (...) {
        if (stop)
            stop();
        for (std::thread& thread: threads)
            thread.join();
        throw;
    }
    for (std::thread& thread: threads)
        thread.join();
    for (const std::exception_ptr& exception_ptr: exception_ptrs)
        if (exception_ptr)
            std::rethrow_exception(exception_ptr);
}

}

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#elif defined(__APPLE__)
#include <mach/mach.h>
#else
#include <cstdio>
#include <unistd.h>
#endif

namespace packingsolver
{

/**
 * Return the current resident set size (physical memory in use) of the calling
 * process, in mebibytes.  Returns 0 if it cannot be determined.
 *
 * This is meant to be sampled cheaply at the existing cooperative stop
 * checkpoints, not called for every search node.
 */
inline std::size_t current_memory_megabytes()
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
        return (std::size_t)(pmc.WorkingSetSize / (1024 * 1024));
    return 0;
#elif defined(__APPLE__)
    mach_task_basic_info info;
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(
                mach_task_self(),
                MACH_TASK_BASIC_INFO,
                (task_info_t)&info,
                &count) == KERN_SUCCESS) {
        return (std::size_t)(info.resident_size / (1024 * 1024));
    }
    return 0;
#else
    // Linux / other: parse '/proc/self/statm'.  The second field is the
    // resident set size expressed in pages.
    std::FILE* file = std::fopen("/proc/self/statm", "r");
    if (file == nullptr)
        return 0;
    unsigned long size_pages = 0;
    unsigned long resident_pages = 0;
    int read = std::fscanf(file, "%lu %lu", &size_pages, &resident_pages);
    std::fclose(file);
    if (read != 2)
        return 0;
    long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0)
        page_size = 4096;
    return (std::size_t)(((unsigned long long)resident_pages
                * (unsigned long long)page_size) / (1024ULL * 1024ULL));
#endif
}

/**
 * Monitor of the memory usage, in a background thread: it signals the
 * algorithms to stop when the memory limit is reached.
 *
 * Every second, it reports the current memory usage with
 * 'algorithm_formatter.update_maximum_memory()', and sets
 * 'algorithm_formatter.end_boolean()' to true if it is greater than or equal
 * to 'parameters.memory_limit_megabytes'.
 *
 * It ends when it is destroyed, or when 'algorithm_formatter.end_boolean()' or
 * 'parameters.timer.needs_to_end()' becomes true. If the memory limit isn't
 * reached, it doesn't modify 'algorithm_formatter.end_boolean()', which also
 * stops what runs after the algorithms (e.g. the post-process).
 */
template<typename AlgorithmFormatter, typename Parameters>
class MemoryMonitor
{

public:

    /** Constructor: start the monitor, if there is a memory limit. */
    MemoryMonitor(
            AlgorithmFormatter& algorithm_formatter,
            const Parameters& parameters):
        algorithm_formatter_(algorithm_formatter),
        parameters_(parameters)
    {
        if (parameters.memory_limit_megabytes > 0)
            thread_ = std::thread([this]() { monitor(); });
    }

    /** Destructor: end the monitor, without waiting for its next measure. */
    ~MemoryMonitor()
    {
        if (!thread_.joinable())
            return;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            done_ = true;
        }
        condition_variable_.notify_one();
        thread_.join();
    }

    MemoryMonitor(const MemoryMonitor&) = delete;
    MemoryMonitor& operator=(const MemoryMonitor&) = delete;

private:

    void monitor()
    {
        std::unique_lock<std::mutex> lock(mutex_);
        while (!condition_variable_.wait_for(
                    lock,
                    std::chrono::seconds(1),
                    [this]() { return done_; })) {
            if (algorithm_formatter_.end_boolean()
                    || parameters_.timer.needs_to_end())
                return;
            Megabytes memory_megabytes = (Megabytes)current_memory_megabytes();
            algorithm_formatter_.update_maximum_memory(memory_megabytes);
            if (memory_megabytes >= parameters_.memory_limit_megabytes)
                algorithm_formatter_.end_boolean() = true;
        }
    }

    AlgorithmFormatter& algorithm_formatter_;

    const Parameters& parameters_;

    /** Mutex protecting 'done_'. */
    std::mutex mutex_;

    std::condition_variable condition_variable_;

    /** True when the monitor must end. */
    bool done_ = false;

    std::thread thread_;

};

/**
 * Overload of 'run' that derives parallelism from 'parameters.optimization_mode'
 * and monitors the memory usage while the tasks run (see 'MemoryMonitor').
 */
template<typename AlgorithmFormatter, typename Parameters>
inline void run(
        const std::vector<std::function<void()>>& tasks,
        AlgorithmFormatter& algorithm_formatter,
        const Parameters& parameters)
{
    MemoryMonitor<AlgorithmFormatter, Parameters> memory_monitor(
            algorithm_formatter,
            parameters);
    std::function<void()> stop = [&algorithm_formatter]() {
        algorithm_formatter.end_boolean() = true;
    };
    // The second argument is an rvalue: with a 'bool' variable, this overload
    // would be selected again.
    run(tasks,
            parameters.optimization_mode != OptimizationMode::NotAnytimeSequential,
            stop);
}

}

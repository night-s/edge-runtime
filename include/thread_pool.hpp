#ifndef EDGE_RUNTIME_THREAD_POOL_HPP
#define EDGE_RUNTIME_THREAD_POOL_HPP

#include <thread>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <functional>
#include <vector>
#include <atomic>

namespace edge {

class ThreadPool {
public:
    explicit ThreadPool(size_t num_threads);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    bool submit(std::function<void()> task);
    void shutdown();

    size_t pending_count() const;
    size_t thread_count() const;

private:
    void worker_loop();

    std::vector<std::thread> workers_;
    std::deque<std::function<void()>> task_queue_;
    mutable std::mutex queue_mutex_;
    std::condition_variable cond_;
    
    std::atomic<bool> stop_flag_;
    std::atomic<size_t> active_count_;
};

} // namespace edge

#endif
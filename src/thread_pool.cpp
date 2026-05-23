#include "thread_pool.hpp"

namespace edge {

ThreadPool::ThreadPool(size_t num_threads)
    : stop_flag_(false)
    , active_count_(0)
{
    workers_.reserve(num_threads);
    for (size_t i = 0; i < num_threads; ++i) {
        workers_.emplace_back(&ThreadPool::worker_loop, this);
    }
}

ThreadPool::~ThreadPool() {
    shutdown();
}

bool ThreadPool::submit(std::function<void()> task) {
    if (!task) {
        return false;
    }
    if (stop_flag_.load()) {
        return false;
    }
    
    {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        if (stop_flag_.load()) {
            return false;
        }
        task_queue_.push_back(std::move(task));
    }
    
    cond_.notify_one();
    return true;
}

void ThreadPool::shutdown() {
    bool expected = false;
    if (!stop_flag_.compare_exchange_strong(expected, true)) {
        return;
    }
    
    cond_.notify_all();
    
    for (auto& t : workers_) {
        if (t.joinable()) {
            t.join();
        }
    }
    workers_.clear();
}

size_t ThreadPool::pending_count() const {
    std::unique_lock<std::mutex> lock(queue_mutex_);
    return task_queue_.size();
}

size_t ThreadPool::thread_count() const {
    return workers_.size();
}

void ThreadPool::worker_loop() {
    while (true) {
        std::function<void()> task;
        
        {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            
            // 虚假唤醒防护：必须检查 stop_flag_ 和队列非空
            cond_.wait(lock, [this] {
                return stop_flag_.load() || !task_queue_.empty();
            });
            
            if (stop_flag_.load() && task_queue_.empty()) {
                return;
            }
            
            task = std::move(task_queue_.front());
            task_queue_.pop_front();
        }
        
        ++active_count_;
        task();
        --active_count_;
    }
}

} // namespace edge
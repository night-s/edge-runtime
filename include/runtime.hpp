#ifndef EDGE_RUNTIME_RUNTIME_HPP
#define EDGE_RUNTIME_RUNTIME_HPP

#include <memory>
#include <thread>
#include <functional>
#include <cstdint>
#include <chrono>
#include "thread_pool.hpp"
#include "reactor.hpp"
#include "task.hpp"

namespace edge {

class EdgeRuntime {
public:
    struct Config {
        size_t thread_pool_size = 4;
        size_t task_pool_size = 10000;
    };

    EdgeRuntime();
    ~EdgeRuntime();

    EdgeRuntime(const EdgeRuntime&) = delete;
    EdgeRuntime& operator=(const EdgeRuntime&) = delete;

    bool init(const Config& config);

    // 启动 Reactor 事件循环（非阻塞，内部创建线程）
    void start();
    // 停止 Reactor 并等待线程结束，同时关闭线程池
    void stop();

    // 投递后台任务到线程池（自动使用 TaskPool 分配任务对象）
    bool post(std::function<void()> task);

    // 定时器接口，委托给 Reactor
    uint64_t schedule_once(std::chrono::milliseconds delay, std::function<void()> callback);
    uint64_t schedule_periodic(std::chrono::milliseconds interval, std::function<void()> callback);
    bool cancel_timer(uint64_t id);

    // 网络事件注册，委托给 Reactor
    bool register_socket(int fd, uint32_t events, std::function<void(uint32_t)> callback);
    bool unregister_socket(int fd);

private:
    std::unique_ptr<ThreadPool> thread_pool_;
    std::unique_ptr<Reactor> reactor_;
    std::unique_ptr<TaskPool> task_pool_;
    std::thread reactor_thread_;
    bool initialized_;
};

} // namespace edge

#endif
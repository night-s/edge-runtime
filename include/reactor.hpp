#ifndef EDGE_RUNTIME_REACTOR_HPP
#define EDGE_RUNTIME_REACTOR_HPP

#include <cstdint>
#include <functional>
#include <mutex>
#include <unordered_map>
#include <chrono>
#include "timer_scheduler.hpp"

namespace edge {

class Reactor {
public:
    Reactor();
    ~Reactor();

    Reactor(const Reactor&) = delete;
    Reactor& operator=(const Reactor&) = delete;

    // 注册 fd 事件到 epoll，events 为 EPOLLIN / EPOLLOUT 等位掩码
    bool add_fd(int fd, uint32_t events, std::function<void(uint32_t)> callback);
    bool remove_fd(int fd);

    // 定时器接口，委托给 TimerScheduler
    uint64_t schedule_once(std::chrono::milliseconds delay, std::function<void()> callback);
    uint64_t schedule_periodic(std::chrono::milliseconds interval, std::function<void()> callback);
    bool cancel_timer(uint64_t id);

    void run();   // 启动事件循环（阻塞直到 stop）
    void stop();  // 安全停止

private:
    void update_timerfd();      // 根据 next_expiry 重置 timerfd
    void handle_timer_event();  // 读取 timerfd，poll 到期任务并执行
    void wakeup_epoll();        // 写入 eventfd 强制 epoll_wait 返回

    int epoll_fd_;
    int timer_fd_;
    int event_fd_;
    bool stop_flag_;

    TimerScheduler scheduler_;

    struct FdContext {
        int fd;
        std::function<void(uint32_t)> callback;
    };
    std::unordered_map<int, FdContext> fd_contexts_;
    mutable std::mutex fd_mutex_;
};

} // namespace edge

#endif
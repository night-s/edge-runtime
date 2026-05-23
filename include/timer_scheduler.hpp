#ifndef EDGE_RUNTIME_TIMER_SCHEDULER_HPP
#define EDGE_RUNTIME_TIMER_SCHEDULER_HPP

#include <cstdint>
#include <vector>
#include <functional>
#include <chrono>

namespace edge {

struct ScheduledTask {
    uint64_t id;
    std::chrono::steady_clock::time_point next_run;
    std::chrono::milliseconds interval;
    std::function<void()> callback;
    bool cancelled;

    ScheduledTask(uint64_t task_id, std::chrono::steady_clock::time_point run_time,
                  std::chrono::milliseconds inter, std::function<void()> cb)
        : id(task_id)
        , next_run(run_time)
        , interval(inter)
        , callback(std::move(cb))
        , cancelled(false)
    {}
};

class TimerScheduler {
public:
    TimerScheduler();
    
    uint64_t schedule_once(std::chrono::milliseconds delay, std::function<void()> callback);
    uint64_t schedule_periodic(std::chrono::milliseconds interval, std::function<void()> callback);
    bool cancel(uint64_t id);
    
    // 返回所有到期的回调，由调用者（Reactor）决定执行位置
    std::vector<std::function<void()>> poll(std::chrono::steady_clock::time_point now);
    
    // 返回最近到期时间；无任务返回 time_point::max()
    std::chrono::steady_clock::time_point next_expiry() const;
    
    size_t size() const { return heap_.size(); }

private:
    void sift_up(size_t idx);
    void sift_down(size_t idx);
    void pop_top();  // 弹出堆顶并恢复堆性质
    
    std::vector<ScheduledTask> heap_;
    uint64_t next_id_;
};

} // namespace edge

#endif
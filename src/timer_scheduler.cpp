#include "timer_scheduler.hpp"

namespace edge {

TimerScheduler::TimerScheduler()
    : next_id_(1)
{}

uint64_t TimerScheduler::schedule_once(std::chrono::milliseconds delay, std::function<void()> callback) {
    auto now = std::chrono::steady_clock::now();
    uint64_t id = next_id_++;
    heap_.emplace_back(id, now + delay, std::chrono::milliseconds(0), std::move(callback));
    sift_up(heap_.size() - 1);
    return id;
}

uint64_t TimerScheduler::schedule_periodic(std::chrono::milliseconds interval, std::function<void()> callback) {
    if (interval <= std::chrono::milliseconds(0)) {
        return 0; // 无效间隔
    }
    auto now = std::chrono::steady_clock::now();
    uint64_t id = next_id_++;
    heap_.emplace_back(id, now + interval, interval, std::move(callback));
    sift_up(heap_.size() - 1);
    return id;
}

bool TimerScheduler::cancel(uint64_t id) {
    for (auto& task : heap_) {
        if (task.id == id && !task.cancelled) {
            task.cancelled = true;
            return true;
        }
    }
    return false;
}

std::vector<std::function<void()>> TimerScheduler::poll(std::chrono::steady_clock::time_point now) {
    std::vector<std::function<void()>> expired;
    
    while (!heap_.empty()) {
        // 清理堆顶已取消的死节点
        if (heap_.front().cancelled) {
            pop_top();
            continue;
        }
        
        // 最近任务尚未到期
        if (heap_.front().next_run > now) {
            break;
        }
        
        // 取出到期任务
        ScheduledTask task = std::move(heap_.front());
        pop_top();
        
        if (task.cancelled) {
            continue;
        }
        
        if (task.interval > std::chrono::milliseconds(0)) {
            // 周期任务：拷贝 callback 用于本次执行，然后更新下次时间并插回堆
            expired.push_back(task.callback); // 拷贝
            task.next_run += task.interval;
            // 若系统延迟严重，避免连续追赶，以 now 为基准重新对齐
            if (task.next_run <= now) {
                task.next_run = now + task.interval;
            }
            heap_.push_back(std::move(task));
            sift_up(heap_.size() - 1);
        } else {
            // 单次任务：直接 move callback，零拷贝
            expired.push_back(std::move(task.callback));
        }
    }
    
    return expired;
}

std::chrono::steady_clock::time_point TimerScheduler::next_expiry() const {
    for (const auto& task : heap_) {
        if (!task.cancelled) {
            return task.next_run;
        }
    }
    return std::chrono::steady_clock::time_point::max();
}

void TimerScheduler::sift_up(size_t idx) {
    if (idx == 0) return;
    size_t parent = (idx - 1) / 2;
    if (heap_[idx].next_run < heap_[parent].next_run) {
        std::swap(heap_[idx], heap_[parent]);
        sift_up(parent);
    }
}

void TimerScheduler::sift_down(size_t idx) {
    size_t n = heap_.size();
    size_t left = 2 * idx + 1;
    size_t right = 2 * idx + 2;
    size_t smallest = idx;
    
    if (left < n && heap_[left].next_run < heap_[smallest].next_run)
        smallest = left;
    if (right < n && heap_[right].next_run < heap_[smallest].next_run)
        smallest = right;
    
    if (smallest != idx) {
        std::swap(heap_[idx], heap_[smallest]);
        sift_down(smallest);
    }
}

void TimerScheduler::pop_top() {
    if (heap_.empty()) return;
    std::swap(heap_.front(), heap_.back());
    heap_.pop_back();
    if (!heap_.empty()) {
        sift_down(0);
    }
}

} // namespace edge
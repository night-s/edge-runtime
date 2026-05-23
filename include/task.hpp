#ifndef EDGE_RUNTIME_TASK_HPP
#define EDGE_RUNTIME_TASK_HPP

#include <cstdint>
#include <functional>
#include "memory_pool.hpp"

namespace edge {

// 任务节点：从内存池分配，内部持有可执行回调
struct Task {
    uint64_t id;
    std::function<void()> callback;

    Task(uint64_t task_id, std::function<void()> cb);
};

// 基于 FixedMemoryPool 的 Task 专属分配器
class TaskPool {
public:
    explicit TaskPool(size_t max_tasks);
    ~TaskPool();

    TaskPool(const TaskPool&) = delete;
    TaskPool& operator=(const TaskPool&) = delete;

    // 从内存池构造一个 Task（placement new）
    Task* allocate(uint64_t id, std::function<void()> callback);
    
    // 显式析构 Task 后归还内存块
    void deallocate(Task* task);

    size_t allocated_count() const;
    size_t capacity() const;

private:
    FixedMemoryPool pool_;
};

} // namespace edge

#endif
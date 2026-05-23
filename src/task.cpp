#include "task.hpp"
#include <new>      // placement new
#include <utility>  // std::move

namespace edge {

Task::Task(uint64_t task_id, std::function<void()> cb)
    : id(task_id)
    , callback(std::move(cb))
{}

TaskPool::TaskPool(size_t max_tasks)
    : pool_(sizeof(Task), max_tasks)
{}

TaskPool::~TaskPool() {
    // 注意：如果池内还有未释放的 Task，这里不会自动析构它们。
    // 框架上层（Runtime）负责在销毁池前清空所有任务。
}

Task* TaskPool::allocate(uint64_t id, std::function<void()> callback) {
    void* mem = pool_.allocate();
    if (mem == nullptr) {
        return nullptr; // 池耗尽
    }
    // placement new：在已分配的原始内存上构造 Task
    return new (mem) Task(id, std::move(callback));
}

void TaskPool::deallocate(Task* task) {
    if (task == nullptr) {
        return;
    }
    // 显式调用析构函数，释放 std::function 内部可能持有的资源
    task->~Task();
    // 归还定长内存块到空闲链表
    pool_.deallocate(task);
}

size_t TaskPool::allocated_count() const {
    return pool_.allocated_count();
}

size_t TaskPool::capacity() const {
    return pool_.capacity();
}

} // namespace edge
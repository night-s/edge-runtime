# EdgeRuntime

面向边缘设备的轻量级事件驱动运行时框架 (C++11)

---

## 项目简介

针对无 RTOS 的 Linux 边缘计算设备，在处理高频传感器数据采集、复杂网络通信等场景时，传统多线程模型存在**上下文切换开销大**、**动态内存分配易产生碎片**等痛点。本项目自研了一套支持**软实时任务调度**与**高效资源管理**的底层运行时框架。

---

## 技术栈

- **C++11**
- **Min-Heap** 软实时调度器
- **Mutex + Condition Variable** 动态线程池
- **侵入式 Free List** 定长内存池 (Slab Allocator)
- **epoll + timerfd** Reactor 事件驱动模型

---

## 架构设计

```
┌─────────────────────────────────────────────────────────────┐
│                        EdgeRuntime                          │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐       │
│  │   post()     │  │ schedule_*() │  │ register_*()│       │
│  │  后台任务投递 │  │  定时器管理   │  │  网络事件注册 │       │
│  └──────┬───────┘  └──────┬───────┘  └──────┬───────┘       │
│         │                 │                  │               │
│  ┌──────▼───────┐  ┌──────▼───────┐  ┌──────▼───────┐       │
│  │   TaskPool   │  │ TimerScheduler│  │   Reactor    │       │
│  │  (内存池化)   │  │  (Min-Heap)  │  │ (epoll+timer)│       │
│  └──────┬───────┘  └──────┬───────┘  └──────┬───────┘       │
│         │                 │                  │               │
│  ┌──────▼───────┐        │         ┌──────▼───────┐       │
│  │  ThreadPool  │◄───────┘         │   eventfd    │       │
│  │ (Mutex + CV) │                  │   timerfd    │       │
│  └──────────────┘                  └──────────────┘       │
└─────────────────────────────────────────────────────────────┘
```

---

## 核心特性

### 1. 高精度软实时任务调度

- 底层采用 **最小堆 (Min-Heap)** 算法构建任务时间队列
- 结合 `std::chrono::steady_clock` 高精度时钟，支持单次与周期任务的准时分发
- 任务调度时间复杂度优化至 **O(log N)**
- 单 timerfd 统一管理所有定时器，避免 fd 资源膨胀

### 2. 低竞争并发与零碎片内存池

- 利用条件变量与互斥锁设计动态线程池，通过 `std::function` 实现任务异步投递解耦
- 针对嵌入式高频小对象分配，自研基于**侵入式空闲链表 (Free List)** 的定长内存池 (Slab Allocator)
- 通过 `placement new` + 显式析构接管对象生命周期，实现 **O(1)** 分配/释放，杜绝系统内存碎片

### 3. 基于 Reactor 的非阻塞事件循环

- 深度集成 Linux **epoll** 机制，统一监听 Socket 网络事件与定时器事件
- `epoll_wait` 超时时间由 Min-Heap 堆顶任务动态计算，实现零空转阻塞
- `eventfd` 支持外部唤醒，保证新定时器能被及时响应

---

## 快速开始

### 环境要求

- Linux (WSL2 / 裸机)
- g++ 支持 C++11
- GNU Make
- Valgrind (用于内存泄漏检测)

```bash
sudo apt update
sudo apt install -y build-essential valgrind
```

### 编译

```bash
git clone https://github.com/yourname/edge-runtime.git
cd edge-runtime
make
```

### 运行主程序

```bash
./build/edge-runtime
```

### 运行全部单元测试

```bash
make test
```

### 运行压测

```bash
make benchmark
```

### 内存泄漏检测 (Valgrind)

```bash
make valgrind
```

---

## 项目结构

```
edge-runtime/
├── Makefile
├── main.cpp                    # 框架演示入口
├── include/
│   ├── memory_pool.hpp         # 定长内存池 (Slab Allocator)
│   ├── task.hpp                # 任务抽象 + TaskPool
│   ├── timer_scheduler.hpp     # Min-Heap 定时调度器
│   ├── thread_pool.hpp         # 动态线程池 (Mutex + CV)
│   ├── reactor.hpp             # epoll Reactor 核心
│   └── runtime.hpp             # 统一运行时封装
├── src/
│   ├── memory_pool.cpp
│   ├── task.cpp
│   ├── timer_scheduler.cpp
│   ├── thread_pool.cpp
│   ├── reactor.cpp
│   └── runtime.cpp
└── tests/
    ├── test_memory_pool.cpp
    ├── test_timer.cpp
    ├── test_thread_pool.cpp
    ├── test_reactor.cpp
    └── benchmark.cpp           # 10,000+ 任务压测
```

---

## 压测数据

在单核受限环境 (WSL2, 2 vCPU, 4GB RAM) 下：

| 指标                      | 结果         |
| ------------------------- | ------------ |
| 单次压测定时器数量        | **10,000+**  |
| 后台任务并发              | **500**      |
| 最大触发抖动 (Max Jitter) | **~5 ms**    |
| 平均触发抖动 (Avg Jitter) | **~1 ms**    |
| 内存泄漏 (Valgrind)       | **0 bytes**  |
| 调度时间复杂度            | **O(log N)** |
| 内存分配时间复杂度        | **O(1)**     |

> 注：WSL2 为虚拟化环境，裸机 Linux 边缘设备上抖动可进一步优化至亚毫秒级。

---

## 关键技术细节

### 侵入式 Free List 内存池

```cpp
// 空闲块本身嵌入 next 指针，不额外分配节点
struct FreeNode { FreeNode* next; };

void* allocate() {
    FreeNode* node = free_list_;      // 弹出头节点
    free_list_ = free_list_->next;
    return node;                       // O(1)
}
```

### 虚假唤醒防护

```cpp
// 必须使用带谓词的 wait，避免 Spurious Wakeup
cond_.wait(lock, [this] {
    return stop_flag_.load() || !task_queue_.empty();
});
```

### 单 timerfd 定时器管理

```cpp
// 所有定时器由 Min-Heap 管理，只设置最近到期时间
auto next = scheduler_.next_expiry();
timerfd_settime(timer_fd_, 0, &its, nullptr);
```


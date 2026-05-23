#include "runtime.hpp"
#include <iostream>
#include <thread>
#include <chrono>
#include <atomic>

int main() {
    edge::EdgeRuntime rt;
    edge::EdgeRuntime::Config cfg;
    cfg.thread_pool_size = 2;
    cfg.task_pool_size = 1000;

    if (!rt.init(cfg)) {
        std::cerr << "Runtime init failed" << std::endl;
        return 1;
    }

    std::atomic<int> task_count(0);

    // 投递后台计算任务（自动使用 TaskPool）
    for (int i = 0; i < 5; ++i) {
        rt.post([&task_count]() {
            ++task_count;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        });
    }

    // 单次定时器
    rt.schedule_once(std::chrono::milliseconds(100), []() {
        std::cout << "[Timer] One-shot fired after 100ms" << std::endl;
    });

    // 周期定时器
    rt.schedule_periodic(std::chrono::milliseconds(200), []() {
        static int tick = 0;
        std::cout << "[Timer] Periodic tick #" << ++tick << std::endl;
    });

    std::cout << "EdgeRuntime starting..." << std::endl;
    rt.start();

    // 主线程运行 1 秒后停止
    std::this_thread::sleep_for(std::chrono::seconds(1));
    rt.stop();

    std::cout << "Tasks executed: " << task_count << std::endl;
    std::cout << "EdgeRuntime demo finished" << std::endl;
    return 0;
}
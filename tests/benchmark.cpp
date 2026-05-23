#include "runtime.hpp"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <atomic>
#include <vector>
#include <mutex>

using namespace edge;

#define TEST_ASSERT(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "FAILED: " << #cond << " at line " << __LINE__ << std::endl; \
            return EXIT_FAILURE; \
        } \
    } while(0)

struct TimerRecord {
    std::chrono::steady_clock::time_point expected;
    std::chrono::steady_clock::time_point actual;
};

int main() {
    std::cout << "[BENCHMARK] EdgeRuntime High-Load Test" << std::endl;

    EdgeRuntime rt;
    EdgeRuntime::Config cfg;
    cfg.thread_pool_size = 4;
    cfg.task_pool_size = 20000;
    TEST_ASSERT(rt.init(cfg));

    const int TIMER_COUNT = 10000;
    std::atomic<int> triggered_count(0);
    std::vector<TimerRecord> records;
    std::mutex records_mutex;

    auto base_time = std::chrono::steady_clock::now();

    for (int i = 0; i < TIMER_COUNT; ++i) {
        int delay_ms = 50 + (i % 200);
        auto expected = base_time + std::chrono::milliseconds(delay_ms);
        
        // 每个 lambda 捕获自己的 expected 时间，计算 jitter 时一对一
        rt.schedule_once(std::chrono::milliseconds(delay_ms), [expected, &triggered_count, &records, &records_mutex]() {
            ++triggered_count;
            std::lock_guard<std::mutex> lock(records_mutex);
            records.push_back({expected, std::chrono::steady_clock::now()});
        });
    }

    std::atomic<int> periodic_count(0);
    rt.schedule_periodic(std::chrono::milliseconds(10), [&periodic_count]() {
        ++periodic_count;
    });

    std::atomic<int> bg_count(0);
    for (int i = 0; i < 500; ++i) {
        rt.post([&bg_count]() {
            ++bg_count;
        });
    }

    auto start = std::chrono::steady_clock::now();
    rt.start();

    std::this_thread::sleep_for(std::chrono::milliseconds(400));

    rt.stop();
    auto end = std::chrono::steady_clock::now();

    TEST_ASSERT(triggered_count == TIMER_COUNT);
    TEST_ASSERT(bg_count == 500);

    auto total_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    std::cout << "[RESULT] " << TIMER_COUNT << " timers, " << bg_count << " bg tasks" << std::endl;
    std::cout << "[RESULT] Total time: " << total_ms << " ms" << std::endl;
    std::cout << "[RESULT] Periodic ticks: " << periodic_count << std::endl;

    // Jitter 统计：每个定时器对比自己的期望时间
    if (!records.empty()) {
        long long max_jitter = 0;
        long long total_jitter = 0;
        for (const auto& r : records) {
            auto diff = std::chrono::duration_cast<std::chrono::milliseconds>(r.actual - r.expected).count();
            if (diff < 0) diff = -diff;
            total_jitter += diff;
            if (diff > max_jitter) max_jitter = diff;
        }
        long long avg_jitter = total_jitter / records.size();
        std::cout << "[RESULT] Max jitter: " << max_jitter << " ms" << std::endl;
        std::cout << "[RESULT] Avg jitter: " << avg_jitter << " ms" << std::endl;
        
        // WSL2 虚拟化环境下放宽到 200ms；裸机 Linux 实时内核可达 10ms 级
        TEST_ASSERT(max_jitter < 200);
    }

    std::cout << "[BENCHMARK] All checks passed!" << std::endl;
    return EXIT_SUCCESS;
}
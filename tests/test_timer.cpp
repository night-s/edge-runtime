#include "timer_scheduler.hpp"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <vector>

using namespace edge;

#define TEST_ASSERT(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "FAILED: " << #cond << " at line " << __LINE__ << std::endl; \
            return EXIT_FAILURE; \
        } \
    } while(0)

int main() {
    std::cout << "[TEST] TimerScheduler" << std::endl;

    // Test 1: 单次任务基本触发
    {
        TimerScheduler sched;
        bool triggered = false;
        uint64_t id = sched.schedule_once(std::chrono::milliseconds(50), [&triggered]() {
            triggered = true;
        });
        TEST_ASSERT(id != 0);
        
        auto start = std::chrono::steady_clock::now();
        while (true) {
            auto now = std::chrono::steady_clock::now();
            auto expired = sched.poll(now);
            if (!expired.empty()) {
                for (auto& cb : expired) cb();
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        auto elapsed = std::chrono::steady_clock::now() - start;
        TEST_ASSERT(triggered);
        TEST_ASSERT(elapsed >= std::chrono::milliseconds(45));
        std::cout << "[PASS] Single-shot timer (delay: " 
                  << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() 
                  << " ms)" << std::endl;
    }

    // Test 2: 周期任务多次触发
    {
        TimerScheduler sched;
        int count = 0;
        uint64_t id = sched.schedule_periodic(std::chrono::milliseconds(30), [&count]() {
            ++count;
        });
        TEST_ASSERT(id != 0);
        
        auto start = std::chrono::steady_clock::now();
        while (count < 5) {
            auto now = std::chrono::steady_clock::now();
            auto expired = sched.poll(now);
            for (auto& cb : expired) cb();
            if (expired.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        auto elapsed = std::chrono::steady_clock::now() - start;
        TEST_ASSERT(count == 5);
        TEST_ASSERT(elapsed >= std::chrono::milliseconds(120));
        std::cout << "[PASS] Periodic timer (5 triggers in " 
                  << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count() 
                  << " ms)" << std::endl;
    }

    // Test 3: 取消任务
    {
        TimerScheduler sched;
        bool triggered = false;
        uint64_t id = sched.schedule_once(std::chrono::milliseconds(20), [&triggered]() {
            triggered = true;
        });
        TEST_ASSERT(sched.cancel(id));
        
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        auto now = std::chrono::steady_clock::now();
        auto expired = sched.poll(now);
        for (auto& cb : expired) cb();
        TEST_ASSERT(!triggered);
        std::cout << "[PASS] Cancel timer" << std::endl;
    }

    // Test 4: 多个任务按时间顺序触发
    {
        TimerScheduler sched;
        std::vector<int> order;
        
        sched.schedule_once(std::chrono::milliseconds(60), [&order]() { order.push_back(3); });
        sched.schedule_once(std::chrono::milliseconds(20), [&order]() { order.push_back(1); });
        sched.schedule_once(std::chrono::milliseconds(40), [&order]() { order.push_back(2); });
        
        while (order.size() < 3) {
            auto now = std::chrono::steady_clock::now();
            auto expired = sched.poll(now);
            for (auto& cb : expired) cb();
            if (expired.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        TEST_ASSERT(order.size() == 3);
        TEST_ASSERT(order[0] == 1);
        TEST_ASSERT(order[1] == 2);
        TEST_ASSERT(order[2] == 3);
        std::cout << "[PASS] Multi-task ordering" << std::endl;
    }

    // Test 5: next_expiry 验证
    {
        TimerScheduler sched;
        auto now = std::chrono::steady_clock::now();
        auto expiry1 = sched.next_expiry();
        TEST_ASSERT(expiry1 == std::chrono::steady_clock::time_point::max());
        
        sched.schedule_once(std::chrono::milliseconds(100), [](){});
        auto expiry2 = sched.next_expiry();
        TEST_ASSERT(expiry2 > now);
        TEST_ASSERT(expiry2 <= now + std::chrono::milliseconds(110));
        std::cout << "[PASS] Next expiry" << std::endl;
    }

    // Test 6: 压力测试 - 10000 个随机定时器
    {
        TimerScheduler sched;
        const int n = 10000;
        int triggered = 0;
        
        for (int i = 0; i < n; ++i) {
            int delay = (i % 100) + 1;
            sched.schedule_once(std::chrono::milliseconds(delay), [&triggered]() {
                ++triggered;
            });
        }
        
        auto start = std::chrono::steady_clock::now();
        while (triggered < n) {
            auto now = std::chrono::steady_clock::now();
            auto expired = sched.poll(now);
            for (auto& cb : expired) cb();
            if (expired.empty()) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        auto elapsed = std::chrono::steady_clock::now() - start;
        TEST_ASSERT(triggered == n);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
        std::cout << "[PASS] Stress test: " << n << " timers in " << ms << " ms" << std::endl;
    }

    std::cout << "[TEST] All TimerScheduler tests passed!" << std::endl;
    return EXIT_SUCCESS;
}
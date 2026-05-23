#include "reactor.hpp"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>
#include <sys/eventfd.h>
#include <sys/epoll.h>
#include <unistd.h>

using namespace edge;

#define TEST_ASSERT(cond) \
    do { \
        if (!(cond)) { \
            std::cerr << "FAILED: " << #cond << " at line " << __LINE__ << std::endl; \
            return EXIT_FAILURE; \
        } \
    } while(0)

int main() {
    std::cout << "[TEST] Reactor" << std::endl;

    // Test 1: 单次定时器
    {
        Reactor reactor;
        std::atomic<bool> triggered(false);
        
        reactor.schedule_once(std::chrono::milliseconds(50), [&triggered]() {
            triggered = true;
        });
        
        std::thread t([&reactor]() {
            reactor.run();
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        reactor.stop();
        t.join();
        
        TEST_ASSERT(triggered);
    }
    std::cout << "[PASS] Single-shot timer via Reactor" << std::endl;

    // Test 2: 周期定时器
    {
        Reactor reactor;
        std::atomic<int> count(0);
        
        reactor.schedule_periodic(std::chrono::milliseconds(30), [&count]() {
            ++count;
        });
        
        std::thread t([&reactor]() {
            reactor.run();
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        reactor.stop();
        t.join();
        
        TEST_ASSERT(count >= 5);
    }
    std::cout << "[PASS] Periodic timer via Reactor" << std::endl;

    // Test 3: eventfd 模拟 I/O 事件
    {
        Reactor reactor;
        int efd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
        TEST_ASSERT(efd >= 0);
        
        std::atomic<uint64_t> received(0);
        bool ok = reactor.add_fd(efd, EPOLLIN, [&received, efd](uint32_t events) {
            (void)events;
            uint64_t val;
            ssize_t s = read(efd, &val, sizeof(val));
            (void)s;
            received = val;
        });
        TEST_ASSERT(ok);
        
        std::thread t([&reactor]() {
            reactor.run();
        });
        
        uint64_t write_val = 42;
        ssize_t s = write(efd, &write_val, sizeof(write_val));
        (void)s;
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        reactor.stop();
        t.join();
        close(efd);
        
        TEST_ASSERT(received == 42);
    }
    std::cout << "[PASS] Eventfd I/O event" << std::endl;

    // Test 4: 取消定时器
    {
        Reactor reactor;
        std::atomic<bool> triggered(false);
        
        uint64_t id = reactor.schedule_once(std::chrono::milliseconds(50), [&triggered]() {
            triggered = true;
        });
        
        reactor.cancel_timer(id);
        
        std::thread t([&reactor]() {
            reactor.run();
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        reactor.stop();
        t.join();
        
        TEST_ASSERT(!triggered);
    }
    std::cout << "[PASS] Cancel timer" << std::endl;

    // Test 5: 多定时器精度（抖动测试）
    {
        Reactor reactor;
        std::vector<std::chrono::steady_clock::time_point> trigger_times;
        std::mutex mtx;
        
        for (int i = 0; i < 5; ++i) {
            reactor.schedule_once(std::chrono::milliseconds(i * 20 + 20), [&trigger_times, &mtx]() {
                std::lock_guard<std::mutex> lock(mtx);
                trigger_times.push_back(std::chrono::steady_clock::now());
            });
        }
        
        auto start = std::chrono::steady_clock::now();
        std::thread t([&reactor]() {
            reactor.run();
        });
        
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        reactor.stop();
        t.join();
        
        TEST_ASSERT(trigger_times.size() == 5);
        for (size_t i = 0; i < trigger_times.size(); ++i) {
            auto expected = start + std::chrono::milliseconds((i + 1) * 20);
            auto diff = trigger_times[i] - expected;
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(diff).count();
            if (ms < 0) ms = -ms;
            TEST_ASSERT(ms < 10); // 抖动 < 10ms
        }
    }
    std::cout << "[PASS] Multi-timer jitter < 10ms" << std::endl;

    std::cout << "[TEST] All Reactor tests passed!" << std::endl;
    return EXIT_SUCCESS;
}
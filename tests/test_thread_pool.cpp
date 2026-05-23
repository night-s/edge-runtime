#include "thread_pool.hpp"
#include <iostream>
#include <cstdlib>
#include <chrono>
#include <atomic>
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
    std::cout << "[TEST] ThreadPool" << std::endl;

    // Test 1: 基本任务投递与执行
    {
        ThreadPool pool(2);
        std::atomic<int> counter(0);
        
        for (int i = 0; i < 10; ++i) {
            pool.submit([&counter]() {
                ++counter;
            });
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        TEST_ASSERT(counter == 10);
        pool.shutdown();
    }
    std::cout << "[PASS] Basic submit/execute" << std::endl;

    // Test 2: 优雅退出（shutdown 后任务全部执行完毕）
    {
        ThreadPool pool(2);
        std::atomic<int> counter(0);
        
        for (int i = 0; i < 100; ++i) {
            pool.submit([&counter]() {
                ++counter;
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            });
        }
        
        pool.shutdown();
        TEST_ASSERT(counter == 100);
    }
    std::cout << "[PASS] Graceful shutdown" << std::endl;

    // Test 3: shutdown 后拒绝新任务
    {
        ThreadPool pool(1);
        pool.shutdown();
        bool ok = pool.submit([]() {});
        TEST_ASSERT(!ok);
    }
    std::cout << "[PASS] Reject after shutdown" << std::endl;

    // Test 4: 多线程并发计算验证
    {
        ThreadPool pool(4);
        std::atomic<int> sum(0);
        const int n = 1000;
        
        for (int i = 0; i < n; ++i) {
            pool.submit([&sum, i]() {
                sum += i;
            });
        }
        
        pool.shutdown();
        int expected = (n - 1) * n / 2;
        TEST_ASSERT(sum == expected);
    }
    std::cout << "[PASS] Concurrent computation" << std::endl;

    // Test 5: 压力测试 - 10000 任务
    {
        ThreadPool pool(4);
        std::atomic<int> count(0);
        const int n = 10000;
        
        auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) {
            pool.submit([&count]() {
                ++count;
            });
        }
        pool.shutdown();
        auto end = std::chrono::steady_clock::now();
        
        TEST_ASSERT(count == n);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        std::cout << "[PASS] Stress test: " << n << " tasks in " << ms << " ms" << std::endl;
    }

    // Test 6: 空任务拒绝
    {
        ThreadPool pool(1);
        bool ok = pool.submit(std::function<void()>());
        TEST_ASSERT(!ok);
        pool.shutdown();
    }
    std::cout << "[PASS] Empty task rejection" << std::endl;

    std::cout << "[TEST] All ThreadPool tests passed!" << std::endl;
    return EXIT_SUCCESS;
}
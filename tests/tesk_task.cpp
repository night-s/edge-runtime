#include "task.hpp"
#include <iostream>
#include <cstdlib>
#include <chrono>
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
    std::cout << "[TEST] TaskPool" << std::endl;

    // Test 1: 基本分配、执行、释放
    {
        TaskPool pool(10);
        TEST_ASSERT(pool.capacity() == 10);
        TEST_ASSERT(pool.allocated_count() == 0);

        int counter = 0;
        Task* t = pool.allocate(1, [&counter]() {
            counter = 42;
        });
        TEST_ASSERT(t != nullptr);
        TEST_ASSERT(t->id == 1);
        TEST_ASSERT(pool.allocated_count() == 1);

        t->callback();  // 执行任务
        TEST_ASSERT(counter == 42);

        pool.deallocate(t);
        TEST_ASSERT(pool.allocated_count() == 0);
    }
    std::cout << "[PASS] Basic task allocate/execute/deallocate" << std::endl;

    // Test 2: 池耗尽返回 nullptr
    {
        TaskPool pool(3);
        Task* t1 = pool.allocate(1, [](){});
        Task* t2 = pool.allocate(2, [](){});
        Task* t3 = pool.allocate(3, [](){});
        Task* t4 = pool.allocate(4, [](){});
        TEST_ASSERT(t1 && t2 && t3);
        TEST_ASSERT(t4 == nullptr);
        pool.deallocate(t1);
        pool.deallocate(t2);
        pool.deallocate(t3);
    }
    std::cout << "[PASS] TaskPool exhaustion" << std::endl;

    // Test 3: 压力测试 - 大量任务创建、执行、释放
    {
        const size_t n = 1000;
        const int iterations = 50000;
        TaskPool pool(n);
        
        std::vector<Task*> tasks;
        tasks.reserve(n);
        
        int sum = 0;
        auto start = std::chrono::steady_clock::now();
        
        for (int i = 0; i < iterations; ++i) {
            if (tasks.size() < n) {
                // 使用轻量 lambda，利用 std::function 的 SSO（小对象优化）
                // 避免 std::function 内部额外堆分配
                Task* t = pool.allocate(i, [&sum]() {
                    sum += 1;
                });
                TEST_ASSERT(t != nullptr);
                tasks.push_back(t);
            } else {
                // 执行并释放一半任务
                size_t mid = tasks.size() / 2;
                for (size_t j = 0; j < mid; ++j) {
                    tasks[j]->callback();
                    pool.deallocate(tasks[j]);
                }
                tasks.erase(tasks.begin(), tasks.begin() + mid);
            }
        }
        
        // 清理剩余
        for (Task* t : tasks) {
            t->callback();
            pool.deallocate(t);
        }
        
        TEST_ASSERT(pool.allocated_count() == 0);
        auto end = std::chrono::steady_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        std::cout << "[PASS] Stress test: " << iterations << " ops in " << ms << " ms" << std::endl;
    }

    std::cout << "[TEST] All TaskPool tests passed!" << std::endl;
    return EXIT_SUCCESS;
}
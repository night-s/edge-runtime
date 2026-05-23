#include "memory_pool.hpp"
#include <iostream>
#include <cstdlib>
#include <cstring>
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
    std::cout << "[TEST] FixedMemoryPool" << std::endl;

    {
        FixedMemoryPool pool(64, 10);
        TEST_ASSERT(pool.capacity() == 10);
        TEST_ASSERT(pool.allocated_count() == 0);

        void* p1 = pool.allocate();
        TEST_ASSERT(p1 != nullptr);
        TEST_ASSERT(pool.allocated_count() == 1);
        TEST_ASSERT(pool.contains(p1));

        void* p2 = pool.allocate();
        TEST_ASSERT(p2 != nullptr);
        TEST_ASSERT(pool.allocated_count() == 2);
        TEST_ASSERT(p1 != p2);

        pool.deallocate(p1);
        TEST_ASSERT(pool.allocated_count() == 1);
        pool.deallocate(p2);
        TEST_ASSERT(pool.allocated_count() == 0);
    }
    std::cout << "[PASS] Basic allocate/deallocate" << std::endl;

    {
        FixedMemoryPool pool(32, 3);
        void* p1 = pool.allocate();
        void* p2 = pool.allocate();
        void* p3 = pool.allocate();
        void* p4 = pool.allocate();
        TEST_ASSERT(p1 != nullptr);
        TEST_ASSERT(p2 != nullptr);
        TEST_ASSERT(p3 != nullptr);
        TEST_ASSERT(p4 == nullptr);
        pool.deallocate(p1);
        pool.deallocate(p2);
        pool.deallocate(p3);
    }
    std::cout << "[PASS] Pool exhaustion" << std::endl;

    {
        FixedMemoryPool pool(64, 5);
        int x = 0;
        pool.deallocate(&x);
        pool.deallocate(nullptr);
        char* fake = new char[64];
        pool.deallocate(fake);
        delete[] fake;
    }
    std::cout << "[PASS] Invalid deallocate safety" << std::endl;

    {
        FixedMemoryPool pool(4, 5);
        TEST_ASSERT(pool.block_size() >= sizeof(void*));
        void* p1 = pool.allocate();
        void* p2 = pool.allocate();
        TEST_ASSERT(p1 != nullptr);
        TEST_ASSERT(p2 != nullptr);
        pool.deallocate(p2);
        pool.deallocate(p1);
    }
    std::cout << "[PASS] Alignment adjustment" << std::endl;

    {
        const size_t block_count = 1000;
        const int iterations = 100000;
        FixedMemoryPool pool(128, block_count);
        
        std::vector<void*> ptrs;
        ptrs.reserve(block_count);

        auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < iterations; ++i) {
            if (ptrs.size() < block_count) {
                void* p = pool.allocate();
                TEST_ASSERT(p != nullptr);
                std::memset(p, 0xAB, pool.block_size());
                ptrs.push_back(p);
            } else {
                size_t idx = ptrs.size() / 2;
                pool.deallocate(ptrs[idx]);
                ptrs.erase(ptrs.begin() + idx);
            }
        }
        for (void* p : ptrs) {
            pool.deallocate(p);
        }
        TEST_ASSERT(pool.allocated_count() == 0);

        auto end = std::chrono::steady_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        std::cout << "[PASS] Stress test: " << iterations << " ops in " << ms << " ms" << std::endl;
    }

    {
        const int n = 100000;
        const size_t sz = 128;
        
        auto t1 = std::chrono::steady_clock::now();
        FixedMemoryPool pool(sz, n);
        std::vector<void*> vp;
        vp.reserve(n);
        for (int i = 0; i < n; ++i) {
            vp.push_back(pool.allocate());
        }
        for (void* p : vp) {
            pool.deallocate(p);
        }
        auto t2 = std::chrono::steady_clock::now();
        
        auto t3 = std::chrono::steady_clock::now();
        std::vector<void*> v;
        v.reserve(n);
        for (int i = 0; i < n; ++i) {
            v.push_back(::operator new(sz));
        }
        for (void* p : v) {
            ::operator delete(p);
        }
        auto t4 = std::chrono::steady_clock::now();

        auto pool_us = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
        auto new_us = std::chrono::duration_cast<std::chrono::microseconds>(t4 - t3).count();
        std::cout << "[INFO] Pool alloc+free " << n << " times: " << pool_us << " us" << std::endl;
        std::cout << "[INFO] New/Delete " << n << " times: " << new_us << " us" << std::endl;
    }

    std::cout << "[TEST] All MemoryPool tests passed!" << std::endl;
    return EXIT_SUCCESS;
}

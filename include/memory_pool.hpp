#ifndef EDGE_RUNTIME_MEMORY_POOL_HPP
#define EDGE_RUNTIME_MEMORY_POOL_HPP

#include <cstddef>

namespace edge {

class FixedMemoryPool {
public:
    explicit FixedMemoryPool(size_t block_size, size_t block_count);
    ~FixedMemoryPool();

    FixedMemoryPool(const FixedMemoryPool&) = delete;
    FixedMemoryPool& operator=(const FixedMemoryPool&) = delete;

    void* allocate();
    void deallocate(void* ptr);

    size_t allocated_count() const { return allocated_count_; }
    size_t capacity() const { return block_count_; }
    size_t block_size() const { return block_size_; }
    
    bool contains(const void* ptr) const;

private:
    struct FreeNode {
        FreeNode* next;
    };

    size_t block_size_;
    size_t block_count_;
    size_t allocated_count_;
    
    char* pool_memory_;
    char* aligned_memory_;
    size_t aligned_size_;
    FreeNode* free_list_;
};

} // namespace edge

#endif

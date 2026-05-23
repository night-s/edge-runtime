#include "memory_pool.hpp"
#include <cstdlib>
#include <cstdint>
#include <new>

namespace edge {

FixedMemoryPool::FixedMemoryPool(size_t block_size, size_t block_count)
    : block_size_(block_size)
    , block_count_(block_count)
    , allocated_count_(0)
    , pool_memory_(nullptr)
    , aligned_memory_(nullptr)
    , aligned_size_(0)
    , free_list_(nullptr)
{
    if (block_count_ == 0) {
        return;
    }

    const size_t ptr_size = sizeof(void*);
    if (block_size_ < ptr_size) {
        block_size_ = ptr_size;
    }
    size_t remainder = block_size_ % ptr_size;
    if (remainder != 0) {
        block_size_ += (ptr_size - remainder);
    }

    aligned_size_ = block_size_ * block_count_;
    size_t alloc_size = aligned_size_ + ptr_size;

    pool_memory_ = static_cast<char*>(std::malloc(alloc_size));
    if (pool_memory_ == nullptr) {
        throw std::bad_alloc();
    }

    uintptr_t raw_addr = reinterpret_cast<uintptr_t>(pool_memory_);
    uintptr_t aligned_addr = (raw_addr + ptr_size - 1) & ~(ptr_size - 1);
    aligned_memory_ = reinterpret_cast<char*>(aligned_addr);

    free_list_ = nullptr;
    for (size_t i = 0; i < block_count_; ++i) {
        char* block = aligned_memory_ + (i * block_size_);
        FreeNode* node = reinterpret_cast<FreeNode*>(block);
        node->next = free_list_;
        free_list_ = node;
    }
}

FixedMemoryPool::~FixedMemoryPool() {
    if (pool_memory_ != nullptr) {
        std::free(pool_memory_);
        pool_memory_ = nullptr;
    }
}

void* FixedMemoryPool::allocate() {
    if (free_list_ == nullptr) {
        return nullptr;
    }

    FreeNode* node = free_list_;
    free_list_ = free_list_->next;
    ++allocated_count_;
    return static_cast<void*>(node);
}

void FixedMemoryPool::deallocate(void* ptr) {
    if (ptr == nullptr) {
        return;
    }

    if (!contains(ptr)) {
        return;
    }

    FreeNode* node = static_cast<FreeNode*>(ptr);
    node->next = free_list_;
    free_list_ = node;
    --allocated_count_;
}

bool FixedMemoryPool::contains(const void* ptr) const {
    if (ptr == nullptr || aligned_memory_ == nullptr || block_count_ == 0) {
        return false;
    }

    const char* p = static_cast<const char*>(ptr);
    if (p < aligned_memory_) {
        return false;
    }
    if (p >= aligned_memory_ + aligned_size_) {
        return false;
    }

    size_t offset = static_cast<size_t>(p - aligned_memory_);
    return (offset % block_size_) == 0;
}

} // namespace edge

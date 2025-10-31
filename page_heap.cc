#include "page_heap.h"
#include "aallocator.h"
#include <sys/mman.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>

namespace aallocator {

PageHeap::PageHeap() : free_pages_(0), unmapped_pages_(0) {
    // Initialize free lists
    for (int i = 0; i <= kMaxPages; i++) {
        free_[i] = nullptr;
    }
}

PageHeap::~PageHeap() {
    // Clean up all spans
    for (int i = 0; i <= kMaxPages; i++) {
        Span* span = free_[i];
        while (span) {
            Span* next = span->next();
            delete span;
            span = next;
        }
    }
}

Span* PageHeap::NewSpan(size_t n) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Search free lists for a suitable span
    for (size_t s = n; s <= kMaxPages; s++) {
        if (free_[s]) {
            Span* span = free_[s];
            RemoveFromFreeList(span);
            
            // If span is larger than requested, split it
            if (span->length() > n) {
                Span* remainder = new Span();
                remainder->set_start(span->start() + n);
                remainder->set_length(span->length() - n);
                remainder->set_size_class(-1);
                
                span->set_length(n);
                
                AddToFreeList(remainder);
                RegisterSpan(remainder);
            }
            
            RegisterSpan(span);
            free_pages_ -= n;
            return span;
        }
    }
    
    // No suitable span found, allocate from system
    return AllocateFromSystem(n);
}

void PageHeap::DeleteSpan(Span* span) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Remove from page map
    for (size_t i = 0; i < span->length(); i++) {
        page_map_.erase(span->start() + i);
    }
    
    // Try to coalesce with adjacent spans
    CoalesceSpan(span);
    
    // Add to appropriate free list
    AddToFreeList(span);
    free_pages_ += span->length();
}

void PageHeap::RegisterSpan(Span* span) {
    for (size_t i = 0; i < span->length(); i++) {
        page_map_[span->start() + i] = span;
    }
}

Span* PageHeap::GetSpan(PageID page_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = page_map_.find(page_id);
    return (it != page_map_.end()) ? it->second : nullptr;
}

void PageHeap::DebugPageMap(PageID page_id) const {
    // Debug function - currently empty
}

void PageHeap::RemoveFromFreeList(Span* span) {
    size_t len = span->length();
    if (len > kMaxPages) len = kMaxPages;
    
    if (span->prev()) {
        span->prev()->set_next(span->next());
    } else {
        free_[len] = span->next();
    }
    
    if (span->next()) {
        span->next()->set_prev(span->prev());
    }
    
    span->set_next(nullptr);
    span->set_prev(nullptr);
}

void PageHeap::AddToFreeList(Span* span) {
    size_t len = span->length();
    if (len > kMaxPages) len = kMaxPages;
    
    span->set_next(free_[len]);
    span->set_prev(nullptr);
    
    if (free_[len]) {
        free_[len]->set_prev(span);
    }
    
    free_[len] = span;
}

Span* PageHeap::AllocateFromSystem(size_t n) {
    // Allocate memory from system
    size_t bytes = n * kPageSize;
    void* ptr = SystemAlloc(bytes);
    
    if (!ptr) {
        return nullptr;
    }
    
    // Create span
    Span* span = new Span();
    span->set_start(AddressToPageID(ptr));
    span->set_length(n);
    span->set_size_class(-1);  // Uninitialized
    
    RegisterSpan(span);
    return span;
}

void PageHeap::CoalesceSpan(Span* span) {
    PageID start = span->start();
    size_t len = span->length();
    
    // Try to coalesce with left neighbor
    if (start > 0) {
        auto it = page_map_.find(start - 1);
        if (it != page_map_.end()) {
            Span* left = it->second;
            if (left->start() + left->length() == start && left->size_class() == -1) {
                // Can coalesce with left
                RemoveFromFreeList(left);
                
                // Update span to include left neighbor
                span->set_start(left->start());
                span->set_length(len + left->length());
                
                // Remove old mappings
                for (size_t i = 0; i < left->length(); i++) {
                    page_map_.erase(left->start() + i);
                }
                
                delete left;
                start = span->start();
                len = span->length();
            }
        }
    }
    
    // Try to coalesce with right neighbor
    auto it = page_map_.find(start + len);
    if (it != page_map_.end()) {
        Span* right = it->second;
        if (right->start() == start + len && right->size_class() == -1) {
            // Can coalesce with right
            RemoveFromFreeList(right);
            
            // Update span to include right neighbor
            span->set_length(len + right->length());
            
            // Remove old mappings
            for (size_t i = 0; i < right->length(); i++) {
                page_map_.erase(right->start() + i);
            }
            
            delete right;
        }
    }
}

void* PageHeap::SystemAlloc(size_t bytes) {
    void* ptr = mmap(nullptr, bytes, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    
    if (ptr == MAP_FAILED) {
        return nullptr;
    }
    
    return ptr;
}

void PageHeap::SystemFree(void* ptr, size_t bytes) {
    munmap(ptr, bytes);
}

} // namespace aallocator

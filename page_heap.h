#ifndef PAGE_HEAP_H
#define PAGE_HEAP_H

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>
#include "aallocator.h"
#include "span.h"

namespace aallocator {

// Page ID type
typedef uintptr_t PageID;

// Convert between addresses and page IDs
inline PageID AddressToPageID(void* addr) {
    return reinterpret_cast<uintptr_t>(addr) / kPageSize;
}

inline void* PageIDToAddress(PageID page_id) {
    return reinterpret_cast<void*>(page_id * kPageSize);
}

// PageHeap manages the allocation of spans of pages
class PageHeap {
public:
    PageHeap();
    ~PageHeap();
    
    // Allocate a span of n pages
    Span* NewSpan(size_t n);
    
    // Delete a span and return it to free lists
    void DeleteSpan(Span* span);
    
    // Register a span in the page map
    void RegisterSpan(Span* span);
    
    // Get the span that contains the given page
    Span* GetSpan(PageID page_id);
    
    // Memory statistics
    size_t GetFreePages() const { return free_pages_; }
    size_t GetAllocatedPages() const { return allocated_pages_; }
    
    // Debug method to check page_map around a specific page_id
    void DebugPageMap(PageID page_id) const;

private:
    // Free lists for different span lengths
    // free_[i] contains spans of length i
    // free_[kMaxPages] contains spans of length >= kMaxPages
    Span* free_[kMaxPages + 1];
    
    // Page map: maps page ID to span
    std::unordered_map<PageID, Span*> page_map_;
    
    // Mutex for thread safety
    mutable std::mutex mutex_;
    
    // Statistics
    size_t free_pages_;
    size_t unmapped_pages_;
    size_t allocated_pages_;
    
    // Helper functions
    void RemoveFromFreeList(Span* span);
    void AddToFreeList(Span* span);
    Span* AllocateFromSystem(size_t n);
    void CoalesceSpan(Span* span);
    
    // System memory allocation
    void* SystemAlloc(size_t bytes);
    void SystemFree(void* ptr, size_t bytes);
};

} // namespace aallocator

#endif // PAGE_HEAP_H

#ifndef AALLOCATOR_H
#define AALLOCATOR_H

#include <cstddef>
#include <cstdint>
#include <atomic>
#include <mutex>

namespace aallocator {

// Configuration constants
static const size_t kPageSize = 8192;  // 8KB pages like tcmalloc
static const size_t kMaxSmallSize = 1024;  // Maximum size for small objects
static const size_t kNumSizeClasses = 64;  // Number of size classes
static const size_t kMaxPages = 128;  // Maximum pages for small allocations

// Red zone configuration for bounds checking
static const uint32_t kRedZoneMagic = 0xDEADBEEF;
static const size_t kRedZoneSize = 8;  // 8 bytes before and after each allocation

// Size class information
struct SizeClass {
    size_t size;           // Size of objects in this class
    size_t pages;          // Number of pages to allocate at once
    size_t objects_per_span; // Number of objects per span
};

// Forward declarations
class ThreadCache;
class CentralFreeList;
class PageHeap;
class Span;

// Main allocator interface - thread-safe
class AAllocator {
public:
    static AAllocator* Instance();
    
    void* Malloc(size_t size);
    void Free(void* ptr);
    void* Realloc(void* ptr, size_t new_size);
    void* Calloc(size_t nmemb, size_t size);
    
    // Debug and stats functions
    bool CheckBounds(void* ptr);  // Check if bounds are intact
    void PrintStats();
    size_t GetAllocatedSize(void* ptr);
    
    // Public accessors for internal components
    const SizeClass* GetSizeClasses() const { return size_classes_; }
    CentralFreeList** GetCentralFreeLists() { return central_freelists_; }
    PageHeap* GetPageHeap() { return page_heap_; }
    
private:
    AAllocator();
    ~AAllocator();
    
    void Initialize();
    void InitializeSizeClasses();
    
    // Get the size class for a given size
    int GetSizeClass(size_t size);
    
    // Get thread-local cache
    ThreadCache* GetThreadCache();
    
    // Allocate/free large objects (> kMaxSmallSize)
    void* AllocateLarge(size_t size);
    void FreeLarge(void* ptr);
    
    // Bounds checking helpers
    void SetRedZones(void* ptr, size_t size);
    bool CheckRedZones(void* ptr);
    
    static AAllocator* instance_;
    static std::once_flag init_flag_;
    
    SizeClass size_classes_[kNumSizeClasses];
    CentralFreeList* central_freelists_[kNumSizeClasses];
    PageHeap* page_heap_;
    
    std::mutex stats_mutex_;
    std::atomic<size_t> total_allocated_;
    std::atomic<size_t> total_freed_;
};

// C-style interface for drop-in replacement
extern "C" {
    void* aa_malloc(size_t size);
    void aa_free(void* ptr);
    void* aa_realloc(void* ptr, size_t new_size);
    void* aa_calloc(size_t nmemb, size_t size);
    
    // Debug functions
    int aa_check_bounds(void* ptr);
    void aa_print_stats();
}

} // namespace aallocator

#endif // AALLOCATOR_H

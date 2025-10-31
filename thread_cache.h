#ifndef THREAD_CACHE_H
#define THREAD_CACHE_H

#include <cstddef>
#include <cstdint>
#include "aallocator.h"

namespace aallocator {

// Forward declaration
class CentralFreeList;

// Per-thread cache for fast allocation/deallocation
class ThreadCache {
public:
    ThreadCache();
    ~ThreadCache();
    
    // Allocate an object of the given size class
    void* Allocate(int size_class);
    
    // Deallocate an object of the given size class
    void Deallocate(void* object, int size_class);
    
    // Get/set the maximum cache size
    size_t max_size() const { return max_size_; }
    void set_max_size(size_t size) { max_size_ = size; }
    
    // Get current cache size
    size_t size() const { return size_; }
    
    // Cleanup - return all objects to central free lists
    void Cleanup();
    
private:
    // Free list for each size class
    struct FreeList {
        void* list;         // Linked list of free objects
        size_t length;      // Number of objects in list
        size_t max_length;  // Maximum length before we return objects
        
        FreeList() : list(nullptr), length(0), max_length(1) {}
    };
    
    FreeList freelist_[kNumSizeClasses];
    size_t size_;       // Total size of all objects in cache
    size_t max_size_;   // Maximum allowed cache size
    
    // Refill cache from central free list
    void FetchFromCentral(int size_class, int num_objects);
    
    // Return objects to central free list
    void ReleaseToCentral(int size_class, int num_objects);
    
    // Slow path allocation
    void* SlowAllocate(int size_class);
    
    // Slow path deallocation  
    void SlowDeallocate(void* object, int size_class);
    
    // Adjust cache sizes
    void IncreaseCacheLimit(int size_class);
    bool ShrinkCache();
};

// Get the thread-local cache for the current thread
ThreadCache* GetThreadCache();

} // namespace aallocator

#endif // THREAD_CACHE_H

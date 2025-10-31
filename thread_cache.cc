#include "thread_cache.h"
#include "central_freelist.h"
#include "aallocator.h"
#include <thread>
#include <algorithm>

namespace aallocator {

// Thread-local storage for ThreadCache
thread_local ThreadCache* thread_cache = nullptr;

static const size_t kInitialCacheSize = 64 * 1024;  // 64KB
static const size_t kMaxCacheSize = 2 * 1024 * 1024; // 2MB

ThreadCache::ThreadCache() : size_(0), max_size_(kInitialCacheSize) {
    // Initialize all free lists
    for (int i = 0; i < kNumSizeClasses; i++) {
        freelist_[i].list = nullptr;
        freelist_[i].length = 0;
        freelist_[i].max_length = 1;
    }
}

ThreadCache::~ThreadCache() {
    Cleanup();
}

void* ThreadCache::Allocate(int size_class) {
    if (size_class < 0 || size_class >= kNumSizeClasses) {
        return nullptr;
    }
    
    FreeList* list = &freelist_[size_class];
    
    if (list->list) {
        // Fast path - get object from cache
        void* result = list->list;
        list->list = *reinterpret_cast<void**>(result);
        list->length--;
        
        AAllocator* allocator = AAllocator::Instance();
        size_ -= allocator->GetSizeClasses()[size_class].size;
        
        return result;
    }
    
    // Slow path - fetch from central cache
    return SlowAllocate(size_class);
}

void ThreadCache::Deallocate(void* object, int size_class) {
    if (!object || size_class < 0 || size_class >= kNumSizeClasses) {
        return;
    }
    
    FreeList* list = &freelist_[size_class];
    AAllocator* allocator = AAllocator::Instance();
    size_t object_size = allocator->GetSizeClasses()[size_class].size;
    
    // Check if we need to return objects to central cache
    if (list->length >= list->max_length) {
        SlowDeallocate(object, size_class);
        return;
    }
    
    // Fast path - add to cache
    *reinterpret_cast<void**>(object) = list->list;
    list->list = object;
    list->length++;
    size_ += object_size;
    
    // Check total cache size
    if (size_ > max_size_) {
        ShrinkCache();
    }
}

void ThreadCache::Cleanup() {
    for (int i = 0; i < kNumSizeClasses; i++) {
        if (freelist_[i].length > 0) {
            ReleaseToCentral(i, freelist_[i].length);
        }
    }
}

void* ThreadCache::SlowAllocate(int size_class) {
    FreeList* list = &freelist_[size_class];
    
    // Determine how many objects to fetch
    int num_objects = std::min(32, std::max(2, static_cast<int>(list->max_length / 2)));
    
    FetchFromCentral(size_class, num_objects);
    
    if (list->list) {
        void* result = list->list;
        list->list = *reinterpret_cast<void**>(result);
        list->length--;
        
        AAllocator* allocator = AAllocator::Instance();
        size_ -= allocator->GetSizeClasses()[size_class].size;
        
        return result;
    }
    
    return nullptr;
}

void ThreadCache::SlowDeallocate(void* object, int size_class) {
    FreeList* list = &freelist_[size_class];
    
    // Add object to list first
    *reinterpret_cast<void**>(object) = list->list;
    list->list = object;
    list->length++;
    
    AAllocator* allocator = AAllocator::Instance();
    size_ += allocator->GetSizeClasses()[size_class].size;
    
    // Return half the objects to central cache
    int num_to_return = list->length / 2;
    if (num_to_return > 0) {
        ReleaseToCentral(size_class, num_to_return);
    }
}

void ThreadCache::FetchFromCentral(int size_class, int num_objects) {
    AAllocator* allocator = AAllocator::Instance();
    CentralFreeList* central = allocator->GetCentralFreeLists()[size_class];
    
    void* start, *end;
    int fetched = central->RemoveRange(&start, &end, num_objects);
    
    if (fetched > 0) {
        FreeList* list = &freelist_[size_class];
        size_t object_size = allocator->GetSizeClasses()[size_class].size;
        
        // Add objects to our cache
        void* current = start;
        for (int i = 0; i < fetched; i++) {
            void* next = *reinterpret_cast<void**>(current);
            *reinterpret_cast<void**>(current) = list->list;
            list->list = current;
            list->length++;
            size_ += object_size;
            
            current = next;
        }
        
        // Increase cache limit if we're alternating between empty and full
        IncreaseCacheLimit(size_class);
    }
}

void ThreadCache::ReleaseToCentral(int size_class, int num_objects) {
    FreeList* list = &freelist_[size_class];
    
    if (list->length < num_objects) {
        num_objects = list->length;
    }
    
    if (num_objects == 0) return;
    
    // Build list of objects to return
    void* start = list->list;
    void* current = start;
    
    for (int i = 1; i < num_objects; i++) {
        current = *reinterpret_cast<void**>(current);
    }
    
    void* end = current;
    void* next = *reinterpret_cast<void**>(current);
    *reinterpret_cast<void**>(current) = nullptr;
    
    // Update our list
    list->list = next;
    list->length -= num_objects;
    
    AAllocator* allocator = AAllocator::Instance();
    size_ -= num_objects * allocator->GetSizeClasses()[size_class].size;
    
    // Return to central cache
    CentralFreeList* central = allocator->GetCentralFreeLists()[size_class];
    central->InsertRange(&start, &end, num_objects);
}

void ThreadCache::IncreaseCacheLimit(int size_class) {
    FreeList* list = &freelist_[size_class];
    
    if (list->max_length < 64) {
        list->max_length = std::min(64ul, list->max_length * 2);
    }
}

bool ThreadCache::ShrinkCache() {
    bool shrunk = false;
    
    // Find the size class with the most objects and return some
    int best_class = -1;
    size_t best_length = 0;
    
    for (int i = 0; i < kNumSizeClasses; i++) {
        if (freelist_[i].length > best_length) {
            best_length = freelist_[i].length;
            best_class = i;
        }
    }
    
    if (best_class >= 0 && best_length > 1) {
        ReleaseToCentral(best_class, best_length / 2);
        shrunk = true;
    }
    
    return shrunk;
}

ThreadCache* GetThreadCache() {
    if (!thread_cache) {
        thread_cache = new ThreadCache();
    }
    return thread_cache;
}

} // namespace aallocator

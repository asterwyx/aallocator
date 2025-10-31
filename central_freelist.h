#ifndef CENTRAL_FREELIST_H
#define CENTRAL_FREELIST_H

#include <cstddef>
#include <mutex>
#include "aallocator.h"
#include "span.h"

namespace aallocator {

// Central free list for a specific size class
class CentralFreeList {
public:
    explicit CentralFreeList(int size_class);
    ~CentralFreeList();
    
    // Remove num_objects from central cache and return them
    int RemoveRange(void** start, void** end, int num_objects);
    
    // Insert range of objects into central cache
    void InsertRange(void** start, void** end, int num_objects);
    
    // Get stats
    size_t length() const { return length_; }
    size_t max_length() const { return max_length_; }
    
private:
    // Size class this central free list manages
    int size_class_;
    
    // Linked list of available objects
    void* objects_;
    
    // Number of objects in the list
    size_t length_;
    
    // Maximum number of objects to keep
    size_t max_length_;
    
    // List of spans that have objects of this size class
    Span* span_list_;
    
    // Mutex for thread safety
    mutable std::mutex mutex_;
    
    // Helper functions
    void* PopObject();
    void PushObject(void* object);
    
    // Populate central cache from page heap
    void Populate();
    
    // Return empty spans to page heap
    void ReleaseEmptySpans();
    
    // Get a new span from page heap
    Span* GetNewSpan();
};

} // namespace aallocator

#endif // CENTRAL_FREELIST_H

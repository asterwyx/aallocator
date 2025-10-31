#ifndef SPAN_H
#define SPAN_H

#include <cstddef>
#include <cstdint>

namespace aallocator {

// A Span represents a contiguous run of pages
class Span {
public:
    Span() : start_(0), length_(0), size_class_(-1), objects_(nullptr), 
             next_(nullptr), prev_(nullptr), refcount_(0), free_objects_(0) {}
    
    // Page management
    uintptr_t start() const { return start_; }
    size_t length() const { return length_; }
    void set_start(uintptr_t start) { start_ = start; }
    void set_length(size_t length) { length_ = length; }
    
    // Size class management
    int size_class() const { return size_class_; }
    void set_size_class(int size_class) { size_class_ = size_class; }
    
    // Free object list management
    void* objects() const { return objects_; }
    void set_objects(void* objects) { objects_ = objects; }
    
    // Doubly-linked list pointers for free lists
    Span* next() const { return next_; }
    Span* prev() const { return prev_; }
    void set_next(Span* next) { next_ = next; }
    void set_prev(Span* prev) { prev_ = prev; }
    
    // Reference counting
    int refcount() const { return refcount_; }
    void inc_refcount() { refcount_++; }
    void dec_refcount() { refcount_--; }
    
    // Free object tracking
    size_t free_objects() const { return free_objects_; }
    void set_free_objects(size_t count) { free_objects_ = count; }
    void inc_free_objects() { free_objects_++; }
    void dec_free_objects() { free_objects_--; }
    
    // Check if span is completely free
    bool empty() const { return free_objects_ == 0; }
    
    // Initialize span for small objects
    void InitForSmallObjects(int size_class, size_t object_size, size_t objects_per_span);
    
    // Pop/push objects from the free list
    void* PopObject();
    void PushObject(void* object);
    
private:
    uintptr_t start_;        // Starting page number
    size_t length_;          // Number of pages in span
    int size_class_;         // Size class (-1 for large objects)
    void* objects_;          // Linked list of free objects
    Span* next_;             // Next span in doubly-linked list
    Span* prev_;             // Previous span in doubly-linked list
    int refcount_;           // Reference count
    size_t free_objects_;    // Number of free objects in span
};

} // namespace aallocator

#endif // SPAN_H

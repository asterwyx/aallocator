#include "span.h"
#include "aallocator.h"
#include "page_heap.h"
#include <cstring>
#include <cstdio> // Added for printf
#include <cstdint> // Added for uintptr_t

namespace aallocator {

void Span::InitForSmallObjects(int size_class, size_t object_size, size_t objects_per_span) {
    size_class_ = size_class;
    free_objects_ = objects_per_span;
    
    // Initialize the free list by linking all objects together
    char* ptr = reinterpret_cast<char*>(PageIDToAddress(start_));
    objects_ = ptr;
    
    for (size_t i = 0; i < objects_per_span - 1; i++) {
        char* current = ptr + i * object_size;
        char* next = ptr + (i + 1) * object_size;
        *reinterpret_cast<void**>(current) = next;
    }
    
    // Last object points to nullptr
    char* last = ptr + (objects_per_span - 1) * object_size;
    *reinterpret_cast<void**>(last) = nullptr;
}

void* Span::PopObject() {
    if (!objects_) {
        return nullptr;
    }
    
    void* result = objects_;
    objects_ = *reinterpret_cast<void**>(objects_);
    free_objects_--;
    
    return result;
}

void Span::PushObject(void* object) {
    if (!object) return;
    
    *reinterpret_cast<void**>(object) = objects_;
    objects_ = object;
    free_objects_++;
}

} // namespace aallocator

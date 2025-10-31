#include "central_freelist.h"
#include "aallocator.h"
#include "page_heap.h"
#include <algorithm>

namespace aallocator {

CentralFreeList::CentralFreeList(int size_class) 
    : size_class_(size_class), objects_(nullptr), length_(0), 
      max_length_(1024), span_list_(nullptr) {
}

CentralFreeList::~CentralFreeList() {
    // Return all spans to page heap
    while (span_list_) {
        Span* next = span_list_->next();
        AAllocator::Instance()->GetPageHeap()->DeleteSpan(span_list_);
        span_list_ = next;
    }
}

int CentralFreeList::RemoveRange(void** start, void** end, int num_objects) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (length_ == 0) {
        Populate();
    }
    
    int removed = 0;
    void* head = nullptr;
    void* tail = nullptr;
    
    while (removed < num_objects && objects_) {
        void* obj = PopObject();
        if (!obj) break;
        
        if (!head) {
            head = tail = obj;
        } else {
            *reinterpret_cast<void**>(tail) = obj;
            tail = obj;
        }
        removed++;
    }
    
    if (tail) {
        *reinterpret_cast<void**>(tail) = nullptr;
    }
    
    *start = head;
    *end = tail;
    
    return removed;
}

void CentralFreeList::InsertRange(void** start, void** end, int num_objects) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    void* current = *start;
    for (int i = 0; i < num_objects && current; i++) {
        void* next = *reinterpret_cast<void**>(current);
        PushObject(current);
        current = next;
    }
    
    // If we have too many objects, release some spans
    if (length_ > max_length_) {
        ReleaseEmptySpans();
    }
}

void* CentralFreeList::PopObject() {
    if (!objects_) {
        return nullptr;
    }
    
    void* result = objects_;
    objects_ = *reinterpret_cast<void**>(objects_);
    length_--;
    
    return result;
}

void CentralFreeList::PushObject(void* object) {
    if (!object) return;
    
    *reinterpret_cast<void**>(object) = objects_;
    objects_ = object;
    length_++;
}

void CentralFreeList::Populate() {
    // Get a new span from page heap
    Span* span = GetNewSpan();
    if (!span) return;
    
    // Initialize the span for our size class
    AAllocator* allocator = AAllocator::Instance();
    const SizeClass* sc = &allocator->GetSizeClasses()[size_class_];
    
    span->InitForSmallObjects(size_class_, sc->size, sc->objects_per_span);
    
    // Add span to our list
    span->set_next(span_list_);
    if (span_list_) {
        span_list_->set_prev(span);
    }
    span_list_ = span;
    
    // Move all objects from span to our free list
    while (!span->empty()) {
        void* obj = span->PopObject();
        if (obj) {
            PushObject(obj);
        }
    }
}

void CentralFreeList::ReleaseEmptySpans() {
    Span* current = span_list_;
    Span* prev = nullptr;
    
    while (current) {
        Span* next = current->next();
        
        if (current->empty() && current->refcount() == 0) {
            // Remove from list
            if (prev) {
                prev->set_next(next);
            } else {
                span_list_ = next;
            }
            
            if (next) {
                next->set_prev(prev);
            }
            
            // Return to page heap
            AAllocator::Instance()->GetPageHeap()->DeleteSpan(current);
        } else {
            prev = current;
        }
        
        current = next;
    }
}

Span* CentralFreeList::GetNewSpan() {
    AAllocator* allocator = AAllocator::Instance();
    const SizeClass* sc = &allocator->GetSizeClasses()[size_class_];
    
    return allocator->GetPageHeap()->NewSpan(sc->pages);
}

} // namespace aallocator

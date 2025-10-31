#include "aallocator.h"
#include "thread_cache.h"
#include "central_freelist.h"
#include "page_heap.h"
#include "span.h"
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <sys/mman.h>
#include <unistd.h>

namespace aallocator {

// Static members
AAllocator* AAllocator::instance_ = nullptr;
std::once_flag AAllocator::init_flag_;

// Size class configuration - similar to tcmalloc
static const int kSizeClasses[] = {
    8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192,
    208, 224, 240, 256, 288, 320, 352, 384, 416, 448, 480, 512, 576, 640,
    704, 768, 832, 896, 960, 1024, 1152, 1280, 1408, 1536, 1664, 1792,
    1920, 2048, 2304, 2560, 2816, 3072, 3328, 3584, 3840, 4096, 4608,
    5120, 5632, 6144, 6656, 7168, 7680, 8192, 9216, 10240, 11264, 12288
};

AAllocator* AAllocator::Instance() {
    std::call_once(init_flag_, []() {
        instance_ = new AAllocator();
        instance_->Initialize();
    });
    return instance_;
}

AAllocator::AAllocator() 
    : page_heap_(nullptr), total_allocated_(0), total_freed_(0) {
    memset(central_freelists_, 0, sizeof(central_freelists_));
}

AAllocator::~AAllocator() {
    for (int i = 0; i < kNumSizeClasses; i++) {
        delete central_freelists_[i];
    }
    delete page_heap_;
}

void AAllocator::Initialize() {
    InitializeSizeClasses();
    
    // Create page heap
    page_heap_ = new PageHeap();
    
    // Create central free lists for each size class
    for (int i = 0; i < kNumSizeClasses; i++) {
        central_freelists_[i] = new CentralFreeList(i);
    }
}

void AAllocator::InitializeSizeClasses() {
    for (int i = 0; i < kNumSizeClasses; i++) {
        size_t size = kSizeClasses[i];
        size_classes_[i].size = size;
        
        // Calculate pages needed - ensure we don't waste too much space
        size_t pages = 1;
        while (pages * kPageSize < size * 8 && pages < 4) {
            pages++;
        }
        size_classes_[i].pages = pages;
        size_classes_[i].objects_per_span = (pages * kPageSize) / size;
    }
}

int AAllocator::GetSizeClass(size_t size) {
    // Add space for red zones
    size += 2 * kRedZoneSize;
    
    for (int i = 0; i < kNumSizeClasses; i++) {
        if (size <= size_classes_[i].size) {
            return i;
        }
    }
    return -1; // Large object
}

void* AAllocator::Malloc(size_t size) {
    if (size == 0) return nullptr;
    
    // Check for large allocations
    if (size > kMaxSmallSize) {
        return AllocateLarge(size);
    }
    
    // Get size class
    int size_class = GetSizeClass(size);
    if (size_class == -1) {
        return AllocateLarge(size);
    }
    
    // Try thread cache first
    ThreadCache* cache = GetThreadCache();
    void* result = cache->Allocate(size_class);
    
    if (result) {
        // Set up red zones
        SetRedZones(result, size);
        
        // Return user pointer (after front red zone)
        void* user_ptr = static_cast<char*>(result) + kRedZoneSize;
        
        total_allocated_.fetch_add(size, std::memory_order_relaxed);
        return user_ptr;
    }
    
    return nullptr;
}

void AAllocator::Free(void* ptr) {
    if (!ptr) return;
    
    // Get actual allocation pointer (before front red zone)
    void* alloc_ptr = static_cast<char*>(ptr) - kRedZoneSize;
    
    // Check red zones
    if (!CheckRedZones(alloc_ptr)) {
        fprintf(stderr, "AAllocator: Bounds violation detected at %p!\n", ptr);
        abort();
    }
    
    // Find the span containing this object
    PageID page_id = AddressToPageID(alloc_ptr);
    Span* span = page_heap_->GetSpan(page_id);
    
    if (!span) {
        fprintf(stderr, "AAllocator: Invalid pointer %p\n", ptr);
        abort();
    }
    
    if (span->size_class() == -1) {
        // Large object
        FreeLarge(alloc_ptr);
    } else {
        // Small object - return to thread cache
        ThreadCache* cache = GetThreadCache();
        cache->Deallocate(alloc_ptr, span->size_class());
        
        size_t size = GetSizeClasses()[span->size_class()].size - 2 * kRedZoneSize;
        total_freed_.fetch_add(size, std::memory_order_relaxed);
    }
}

void* AAllocator::Realloc(void* ptr, size_t new_size) {
    if (!ptr) return Malloc(new_size);
    if (new_size == 0) {
        Free(ptr);
        return nullptr;
    }
    
    size_t old_size = GetAllocatedSize(ptr);
    void* new_ptr = Malloc(new_size);
    
    if (new_ptr) {
        size_t copy_size = old_size < new_size ? old_size : new_size;
        memcpy(new_ptr, ptr, copy_size);
        Free(ptr);
    }
    
    return new_ptr;
}

void* AAllocator::Calloc(size_t nmemb, size_t size) {
    size_t total_size = nmemb * size;
    void* ptr = Malloc(total_size);
    if (ptr) {
        memset(ptr, 0, total_size);
    }
    return ptr;
}

void* AAllocator::AllocateLarge(size_t size) {
    // Calculate pages needed
    size_t total_size = size + 2 * kRedZoneSize;
    size_t pages = (total_size + kPageSize - 1) / kPageSize;
    
    Span* span = page_heap_->NewSpan(pages);
    if (!span) return nullptr;
    
    void* ptr = PageIDToAddress(span->start());
    SetRedZones(ptr, size);
    
    total_allocated_.fetch_add(size, std::memory_order_relaxed);
    return static_cast<char*>(ptr) + kRedZoneSize;
}

void AAllocator::FreeLarge(void* ptr) {
    PageID page_id = AddressToPageID(ptr);
    Span* span = page_heap_->GetSpan(page_id);
    
    if (span) {
        size_t size = span->length() * kPageSize - 2 * kRedZoneSize;
        page_heap_->DeleteSpan(span);
        total_freed_.fetch_add(size, std::memory_order_relaxed);
    }
}

void AAllocator::SetRedZones(void* ptr, size_t size) {
    uint32_t* front_zone = static_cast<uint32_t*>(ptr);
    uint32_t* back_zone = reinterpret_cast<uint32_t*>(
        static_cast<char*>(ptr) + kRedZoneSize + size);
    
    // Set magic values
    front_zone[0] = kRedZoneMagic;
    front_zone[1] = static_cast<uint32_t>(size);
    back_zone[0] = kRedZoneMagic;
    back_zone[1] = static_cast<uint32_t>(size);
}

bool AAllocator::CheckRedZones(void* ptr) {
    uint32_t* front_zone = static_cast<uint32_t*>(ptr);
    if (front_zone[0] != kRedZoneMagic) return false;
    
    uint32_t size = front_zone[1];
    uint32_t* back_zone = reinterpret_cast<uint32_t*>(
        static_cast<char*>(ptr) + kRedZoneSize + size);
    
    return back_zone[0] == kRedZoneMagic && back_zone[1] == size;
}

bool AAllocator::CheckBounds(void* ptr) {
    if (!ptr) return false;
    void* alloc_ptr = static_cast<char*>(ptr) - kRedZoneSize;
    return CheckRedZones(alloc_ptr);
}

ThreadCache* AAllocator::GetThreadCache() {
    return ::aallocator::GetThreadCache();
}

size_t AAllocator::GetAllocatedSize(void* ptr) {
    if (!ptr) return 0;
    
    void* alloc_ptr = static_cast<char*>(ptr) - kRedZoneSize;
    uint32_t* front_zone = static_cast<uint32_t*>(alloc_ptr);
    
    if (front_zone[0] == kRedZoneMagic) {
        return front_zone[1];
    }
    
    return 0;
}

void AAllocator::PrintStats() {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    
    printf("AAllocator Statistics:\n");
    printf("  Total allocated: %zu bytes\n", total_allocated_.load());
    printf("  Total freed: %zu bytes\n", total_freed_.load());
    printf("  Net allocated: %zu bytes\n", 
           total_allocated_.load() - total_freed_.load());
    
    if (page_heap_) {
        printf("  Free pages: %zu\n", page_heap_->GetFreePages());
    }
}

} // namespace aallocator

// C-style interface
extern "C" {

void* aa_malloc(size_t size) {
    return aallocator::AAllocator::Instance()->Malloc(size);
}

void aa_free(void* ptr) {
    aallocator::AAllocator::Instance()->Free(ptr);
}

void* aa_realloc(void* ptr, size_t new_size) {
    return aallocator::AAllocator::Instance()->Realloc(ptr, new_size);
}

void* aa_calloc(size_t nmemb, size_t size) {
    return aallocator::AAllocator::Instance()->Calloc(nmemb, size);
}

int aa_check_bounds(void* ptr) {
    return aallocator::AAllocator::Instance()->CheckBounds(ptr) ? 1 : 0;
}

void aa_print_stats() {
    aallocator::AAllocator::Instance()->PrintStats();
}

}

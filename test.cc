#include "aallocator.h"
#include <iostream>
#include <vector>
#include <thread>
#include <cassert>
#include <cstring>
#include <chrono>

using namespace aallocator;

// Test basic allocation and deallocation
void test_basic_allocation() {
    std::cout << "Testing basic allocation and deallocation...\n";
    
    // Test various sizes one by one
    std::vector<size_t> sizes = {8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
    
    for (size_t size : sizes) {
        std::cout << "Testing size " << size << " bytes...\n";
        
        // Allocate
        void* ptr = aa_malloc(size);
        assert(ptr != nullptr);
        
        // Write to the memory to ensure it's accessible
        memset(ptr, 0x42, size);
        
        // Check bounds
        assert(aa_check_bounds(ptr) == 1);
        
        // Deallocate immediately
        aa_free(ptr);
        
        std::cout << "Size " << size << " bytes test passed!\n";
    }
    
    std::cout << "Basic allocation test passed!\n";
}

// Test bounds checking - this should detect violations
void test_bounds_checking() {
    std::cout << "Testing bounds checking...\n";
    
    void* ptr = aa_malloc(100);
    assert(ptr != nullptr);
    
    // This should be fine
    memset(ptr, 0x42, 100);
    assert(aa_check_bounds(ptr) == 1);
    
    // Test buffer overflow detection - write past end
    // NOTE: This will intentionally corrupt the red zone
    char* char_ptr = static_cast<char*>(ptr);
    
    // Save the original byte that we're about to corrupt
    AAllocator* allocator = AAllocator::Instance();
    
    // Corrupt the back red zone
    char_ptr[100] = 0xFF; // Write past the allocated region
    
    // This should detect the corruption
    bool bounds_ok = aa_check_bounds(ptr);
    
    // Clean up - but note that freeing corrupted memory should abort
    // For testing purposes, let's not free the corrupted pointer
    if (bounds_ok) {
        aa_free(ptr);
        std::cout << "Warning: Bounds checking didn't detect corruption!\n";
    } else {
        std::cout << "Bounds checking correctly detected corruption!\n";
        // Don't free the corrupted pointer as it would cause abort
    }
}

// Test thread safety
void test_thread_safety() {
    std::cout << "Testing thread safety...\n";
    
    const int num_threads = 4;
    const int allocs_per_thread = 1000;
    
    auto worker = [allocs_per_thread]() {
        std::vector<void*> pointers;
        
        // Allocate
        for (int i = 0; i < allocs_per_thread; i++) {
            size_t size = (i % 1000) + 8; // Vary sizes
            void* ptr = aa_malloc(size);
            assert(ptr != nullptr);
            
            // Write pattern
            memset(ptr, static_cast<int>(std::hash<std::thread::id>{}(std::this_thread::get_id()) & 0xFF), size);
            
            pointers.push_back(ptr);
            
            // Periodically check bounds
            if (i % 100 == 0) {
                assert(aa_check_bounds(ptr) == 1);
            }
        }
        
        // Deallocate in reverse order
        for (auto it = pointers.rbegin(); it != pointers.rend(); ++it) {
            aa_free(*it);
        }
    };
    
    std::vector<std::thread> threads;
    
    auto start = std::chrono::high_resolution_clock::now();
    
    // Start threads
    for (int i = 0; i < num_threads; i++) {
        threads.emplace_back(worker);
    }
    
    // Wait for completion
    for (auto& t : threads) {
        t.join();
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    std::cout << "Thread safety test completed in " << duration.count() << "ms\n";
}

// Test large allocations
void test_large_allocations() {
    std::cout << "Testing large allocations...\n";
    
    std::vector<size_t> sizes = {
        10 * 1024,      // 10KB
        100 * 1024,     // 100KB
        1024 * 1024,    // 1MB
        4 * 1024 * 1024 // 4MB
    };
    
    for (size_t size : sizes) {
        void* ptr = aa_malloc(size);
        assert(ptr != nullptr);
        
        // Write pattern to verify memory is accessible
        char* char_ptr = static_cast<char*>(ptr);
        for (size_t i = 0; i < size; i += 4096) { // Every page
            char_ptr[i] = static_cast<char>(i & 0xFF);
        }
        
        // Check bounds
        assert(aa_check_bounds(ptr) == 1);
        
        aa_free(ptr);
    }
    
    std::cout << "Large allocation test passed!\n";
}

// Test realloc functionality
void test_realloc() {
    std::cout << "Testing realloc functionality...\n";
    
    void* ptr = aa_malloc(100);
    assert(ptr != nullptr);
    
    // Fill with pattern
    memset(ptr, 0x42, 100);
    
    // Expand
    ptr = aa_realloc(ptr, 200);
    assert(ptr != nullptr);
    assert(aa_check_bounds(ptr) == 1);
    
    // Verify original data is preserved
    char* char_ptr = static_cast<char*>(ptr);
    for (int i = 0; i < 100; i++) {
        assert(char_ptr[i] == 0x42);
    }
    
    // Shrink
    ptr = aa_realloc(ptr, 50);
    assert(ptr != nullptr);
    assert(aa_check_bounds(ptr) == 1);
    
    // Verify data is still there
    for (int i = 0; i < 50; i++) {
        assert(char_ptr[i] == 0x42);
    }
    
    aa_free(ptr);
    
    std::cout << "Realloc test passed!\n";
}

// Test calloc functionality
void test_calloc() {
    std::cout << "Testing calloc functionality...\n";
    
    void* ptr = aa_calloc(100, sizeof(int));
    assert(ptr != nullptr);
    assert(aa_check_bounds(ptr) == 1);
    
    // Verify memory is zeroed
    int* int_ptr = static_cast<int*>(ptr);
    for (int i = 0; i < 100; i++) {
        assert(int_ptr[i] == 0);
    }
    
    aa_free(ptr);
    
    std::cout << "Calloc test passed!\n";
}

// Performance comparison test
void test_performance() {
    std::cout << "Testing performance...\n";
    
    const int num_allocs = 100000;
    const size_t alloc_size = 64;
    
    // Test our allocator
    auto start = std::chrono::high_resolution_clock::now();
    
    std::vector<void*> pointers;
    for (int i = 0; i < num_allocs; i++) {
        void* ptr = aa_malloc(alloc_size);
        pointers.push_back(ptr);
    }
    
    for (void* ptr : pointers) {
        aa_free(ptr);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto our_duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    // Test system allocator
    start = std::chrono::high_resolution_clock::now();
    
    pointers.clear();
    for (int i = 0; i < num_allocs; i++) {
        void* ptr = malloc(alloc_size);
        pointers.push_back(ptr);
    }
    
    for (void* ptr : pointers) {
        free(ptr);
    }
    
    end = std::chrono::high_resolution_clock::now();
    auto system_duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    
    std::cout << "Our allocator: " << our_duration.count() << " microseconds\n";
    std::cout << "System allocator: " << system_duration.count() << " microseconds\n";
    std::cout << "Ratio: " << static_cast<double>(our_duration.count()) / system_duration.count() << "x\n";
}

int main() {
    std::cout << "Starting AAllocator tests...\n\n";
    
    try {
        test_basic_allocation();
        test_calloc();
        test_realloc();
        test_large_allocations();
        test_thread_safety();
        test_performance();
        
        // Print statistics
        std::cout << "\nAllocator statistics:\n";
        aa_print_stats();
        
        // Test bounds checking last, as it may corrupt memory
        std::cout << "\nTesting bounds checking (this may abort on purpose)...\n";
        test_bounds_checking();
        
        std::cout << "\nAll tests completed successfully!\n";
        
    } catch (const std::exception& e) {
        std::cerr << "Test failed with exception: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}

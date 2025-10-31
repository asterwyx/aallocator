#include "aallocator.h"
#include <iostream>

extern "C" {
    void* aa_malloc(size_t size);
    void aa_free(void* ptr);
}

int main() {
    std::cout << "Debug allocation test starting...\n";
    
    const size_t alloc_size = 64;
    const int counts[] = {5, 10, 20, 50, 100};
    const int num_tests = sizeof(counts) / sizeof(counts[0]);
    
    for (int test = 0; test < num_tests; test++) {
        int count = counts[test];
        std::cout << "\n=== Testing " << count << " allocations ===\n";
        
        void** ptrs = new void*[count];
        
        // 分配阶段
        bool success = true;
        for (int i = 0; i < count; i++) {
            ptrs[i] = aa_malloc(alloc_size);
            if (!ptrs[i]) {
                std::cout << "Allocation failed at index " << i << "\n";
                success = false;
                break;
            }
        }
        
        if (!success) {
            std::cout << "Test failed at " << count << " allocations\n";
            delete[] ptrs;
            break;
        }
        
        std::cout << "All " << count << " allocations successful\n";
        
        // 释放阶段
        for (int i = 0; i < count; i++) {
            aa_free(ptrs[i]);
        }
        
        std::cout << "All " << count << " deallocations successful\n";
        delete[] ptrs;
    }
    
    std::cout << "Debug allocation test completed!\n";
    return 0;
}

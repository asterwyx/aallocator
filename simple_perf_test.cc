#include "aallocator.h"
#include <iostream>
#include <vector>

extern "C" {
    void* aa_malloc(size_t size);
    void aa_free(void* ptr);
}

int main() {
    std::cout << "Simple performance test starting...\n";
    
    const size_t alloc_size = 64;
    std::vector<int> test_counts = {100, 500, 1000, 1500, 2000, 2500, 3000};
    
    for (int count : test_counts) {
        std::cout << "Testing " << count << " allocations...\n";
        
        std::vector<void*> pointers;
        pointers.reserve(count);
        
        bool success = true;
        
        // Allocate
        for (int i = 0; i < count; i++) {
            void* ptr = aa_malloc(alloc_size);
            if (!ptr) {
                std::cout << "Allocation failed at " << i << "\n";
                success = false;
                break;
            }
            pointers.push_back(ptr);
        }
        
        if (!success) {
            std::cout << "Test failed at " << count << " allocations\n";
            break;
        }
        
        std::cout << "  All " << count << " allocations successful\n";
        
        // Free all
        for (void* ptr : pointers) {
            aa_free(ptr);
        }
        
        std::cout << "  All " << count << " deallocations successful\n";
    }
    
    std::cout << "Simple performance test completed!\n";
    return 0;
}

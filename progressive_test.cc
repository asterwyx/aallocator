#include "aallocator.h"
#include <iostream>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" {
    void* aa_malloc(size_t size);
    void aa_free(void* ptr);
    int aa_check_bounds(void* ptr);
}

int main() {
    std::cout << "Progressive test starting...\n";
    
    try {
        // Test sizes from the original test, one by one
        std::vector<size_t> sizes = {8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
        
        for (size_t i = 0; i < sizes.size(); i++) {
            size_t size = sizes[i];
            std::cout << "\n=== Testing size " << size << " bytes ===\n";
            
            // Allocate
            std::cout << "Allocating " << size << " bytes...\n";
            void* ptr = aa_malloc(size);
            
            if (!ptr) {
                std::cout << "ERROR: Allocation failed for size " << size << "\n";
                return 1;
            }
            
            std::cout << "Allocation successful, ptr = " << ptr << "\n";
            
            // Write to memory
            std::cout << "Writing to memory...\n";
            memset(ptr, 0x42, size);
            std::cout << "memset completed\n";
            
            // Check bounds
            std::cout << "Checking bounds...\n";
            int bounds_ok = aa_check_bounds(ptr);
            std::cout << "Bounds check result: " << bounds_ok << "\n";
            
            if (!bounds_ok) {
                std::cout << "ERROR: Bounds check failed!\n";
                return 1;
            }
            
            // Deallocate immediately
            std::cout << "Freeing ptr = " << ptr << "\n";
            aa_free(ptr);
            std::cout << "Free successful\n";
            
            std::cout << "Size " << size << " test completed successfully!\n";
        }
        
        std::cout << "\n=== All progressive tests completed successfully! ===\n";
        
    } catch (...) {
        std::cout << "Exception caught!\n";
        return 1;
    }
    
    return 0;
}

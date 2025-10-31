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
    std::cout << "Simple test starting...\n";
    
    try {
        // Test multiple allocations like the original test
        std::vector<size_t> sizes = {8, 16, 32, 64};
        std::vector<void*> pointers;
        
        std::cout << "Allocating multiple sizes...\n";
        for (size_t size : sizes) {
            std::cout << "Allocating " << size << " bytes...\n";
            void* ptr = aa_malloc(size);
            
            if (!ptr) {
                std::cout << "Allocation failed for size " << size << "\n";
                return 1;
            }
            
            std::cout << "Allocation successful, ptr = " << ptr << "\n";
            
            // Write to memory
            std::cout << "Writing to memory...\n";
            memset(ptr, 0x42, size);
            std::cout << "memset completed\n";
            
            pointers.push_back(ptr);
            
            // Check bounds
            std::cout << "Checking bounds...\n";
            int bounds_ok = aa_check_bounds(ptr);
            std::cout << "Bounds check result: " << bounds_ok << "\n";
        }
        
        // Deallocate
        std::cout << "Deallocating...\n";
        for (void* ptr : pointers) {
            std::cout << "Freeing ptr = " << ptr << "\n";
            aa_free(ptr);
            std::cout << "Free successful\n";
        }
        
        std::cout << "All tests completed successfully!\n";
        
    } catch (...) {
        std::cout << "Exception caught!\n";
    }
    
    return 0;
}

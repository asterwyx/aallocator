#include "aallocator.h"
#include <cstdio>

extern "C" {
    void* aa_malloc(size_t size);
    void aa_free(void* ptr);
}

int main() {
    printf("Minimal test starting...\n");
    
    printf("Allocating 8 bytes...\n");
    void* ptr = aa_malloc(8);
    
    if (!ptr) {
        printf("Allocation failed!\n");
        return 1;
    }
    
    printf("Allocation successful: %p\n", ptr);
    
    printf("Freeing...\n");
    aa_free(ptr);
    
    printf("Minimal test completed!\n");
    return 0;
}

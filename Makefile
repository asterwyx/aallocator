# Makefile for AAllocator
CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -pthread -fPIC
DEBUG_FLAGS = -g -DDEBUG -O0
LDFLAGS = -pthread

# Directories
SRCDIR = .
OBJDIR = obj
LIBDIR = lib

# Source files
SOURCES = aallocator.cc span.cc page_heap.cc thread_cache.cc central_freelist.cc
OBJECTS = $(SOURCES:%.cc=$(OBJDIR)/%.o)

# Targets
TARGET = test_aallocator
LIBRARY = $(LIBDIR)/libaallocator.so
STATIC_LIB = $(LIBDIR)/libaallocator.a

# Default target
all: $(TARGET) $(LIBRARY) $(STATIC_LIB)

# Create directories
$(OBJDIR):
	mkdir -p $(OBJDIR)

$(LIBDIR):
	mkdir -p $(LIBDIR)

# Compile source files
$(OBJDIR)/%.o: $(SRCDIR)/%.cc | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Build test executable
$(TARGET): $(OBJECTS) $(OBJDIR)/test.o | $(OBJDIR)
	$(CXX) $(OBJECTS) $(OBJDIR)/test.o -o $@ $(LDFLAGS)

# Build shared library
$(LIBRARY): $(OBJECTS) | $(LIBDIR)
	$(CXX) -shared $(OBJECTS) -o $@ $(LDFLAGS)

# Build static library
$(STATIC_LIB): $(OBJECTS) | $(LIBDIR)
	ar rcs $@ $(OBJECTS)

# Test target
test.o: test.cc
	$(CXX) $(CXXFLAGS) -c test.cc -o $(OBJDIR)/test.o

# Debug build
debug: CXXFLAGS += $(DEBUG_FLAGS)
debug: clean $(TARGET)

# Run tests
test: $(TARGET)
	./$(TARGET)

# Run tests with memory checking (if valgrind is available)
memcheck: $(TARGET)
	@if command -v valgrind >/dev/null 2>&1; then \
		echo "Running with valgrind..."; \
		valgrind --tool=memcheck --leak-check=full --show-leak-kinds=all ./$(TARGET); \
	else \
		echo "Valgrind not found, running normal test..."; \
		./$(TARGET); \
	fi

# Performance test with optimizations
perf: CXXFLAGS = -std=c++17 -O3 -DNDEBUG -pthread -fPIC
perf: clean $(TARGET)
	@echo "Running performance test..."
	./$(TARGET)

# Install headers and library
install: $(LIBRARY) $(STATIC_LIB)
	@echo "Installing AAllocator..."
	sudo mkdir -p /usr/local/include/aallocator
	sudo cp aallocator.h /usr/local/include/aallocator/
	sudo cp span.h /usr/local/include/aallocator/
	sudo cp page_heap.h /usr/local/include/aallocator/
	sudo cp thread_cache.h /usr/local/include/aallocator/
	sudo cp central_freelist.h /usr/local/include/aallocator/
	sudo mkdir -p /usr/local/lib
	sudo cp $(LIBRARY) /usr/local/lib/
	sudo cp $(STATIC_LIB) /usr/local/lib/
	sudo ldconfig

# Uninstall
uninstall:
	@echo "Uninstalling AAllocator..."
	sudo rm -rf /usr/local/include/aallocator
	sudo rm -f /usr/local/lib/libaallocator.so
	sudo rm -f /usr/local/lib/libaallocator.a
	sudo ldconfig

# Clean build files
clean:
	rm -rf $(OBJDIR) $(LIBDIR) $(TARGET)

# Format code (if clang-format is available)
format:
	@if command -v clang-format >/dev/null 2>&1; then \
		echo "Formatting code..."; \
		clang-format -i *.cc *.h; \
	else \
		echo "clang-format not found, skipping formatting"; \
	fi

# Static analysis (if cppcheck is available)
analyze:
	@if command -v cppcheck >/dev/null 2>&1; then \
		echo "Running static analysis..."; \
		cppcheck --enable=all --std=c++17 --platform=unix64 *.cc *.h; \
	else \
		echo "cppcheck not found, skipping analysis"; \
	fi

# Generate documentation (if doxygen is available)
docs:
	@if command -v doxygen >/dev/null 2>&1; then \
		echo "Generating documentation..."; \
		doxygen Doxyfile 2>/dev/null || echo "Doxyfile not found, skipping documentation"; \
	else \
		echo "doxygen not found, skipping documentation"; \
	fi

# Show project statistics
stats:
	@echo "=== AAllocator Project Statistics ==="
	@echo "Source files:"
	@wc -l *.cc *.h | tail -1
	@echo ""
	@echo "Functions and classes:"
	@grep -E "^(class|struct|.*\(\)|.*{).*$$" *.cc *.h | wc -l
	@echo ""
	@echo "Comments:"
	@grep -E "^\s*//" *.cc *.h | wc -l

# Help target
help:
	@echo "AAllocator Build System"
	@echo "======================"
	@echo ""
	@echo "Targets:"
	@echo "  all       - Build test executable and libraries (default)"
	@echo "  test      - Build and run tests"
	@echo "  debug     - Build with debug flags"
	@echo "  perf      - Build optimized version and run performance test"
	@echo "  memcheck  - Run tests with valgrind (if available)"
	@echo "  install   - Install headers and libraries system-wide"
	@echo "  uninstall - Remove installed files"
	@echo "  clean     - Remove build files"
	@echo "  format    - Format code with clang-format (if available)"
	@echo "  analyze   - Run static analysis with cppcheck (if available)"
	@echo "  docs      - Generate documentation with doxygen (if available)"
	@echo "  stats     - Show project statistics"
	@echo "  help      - Show this help message"
	@echo ""
	@echo "Examples:"
	@echo "  make          # Build everything"
	@echo "  make test     # Build and run tests"
	@echo "  make debug    # Build debug version"
	@echo "  make clean    # Clean build files"

.PHONY: all test debug perf memcheck install uninstall clean format analyze docs stats help

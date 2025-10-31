# AAllocator - 实验性内存分配器

AAllocator是一个基于tcmalloc设计原理的实验性内存分配器，专门设计用来检测内存越界写错误，同时保持高效的性能和空间利用率。

## 特性

- **越界写检测**: 使用Red Zone技术在每个分配块前后添加保护区域，能够检测缓冲区溢出
- **节省空间**: 相比Guard Pages方案，Red Zone只需要额外的16字节开销
- **tcmalloc兼容**: 基于tcmalloc的三层架构设计，保持高性能
- **线程安全**: 支持多线程环境下的并发分配和释放
- **统计信息**: 提供内存使用统计和调试信息

## 架构设计

AAllocator采用与tcmalloc相似的三层架构：

```
┌─────────────────┐
│   Front-end     │  ThreadCache (线程本地缓存)
│   (ThreadCache) │  - 快速分配路径
└─────────────────┘  - 无锁操作
         │
┌─────────────────┐
│   Middle-end    │  CentralFreeList (中央空闲列表)
│ (CentralFreeList)│  - 大小类别管理
└─────────────────┘  - 线程间共享
         │
┌─────────────────┐
│   Back-end      │  PageHeap (页面堆)
│   (PageHeap)    │  - 系统内存管理
└─────────────────┘  - Span管理
```

### 越界检测机制

每个分配的内存块结构如下：

```
┌──────────┬─────────────────┬──────────┐
│Red Zone  │   User Data     │Red Zone  │
│ (8 bytes)│                 │ (8 bytes)│
│0xDEADBEEF│                 │0xDEADBEEF│
│   size   │                 │   size   │
└──────────┴─────────────────┴──────────┘
```

- 前后Red Zone各8字节
- 包含魔术数字(0xDEADBEEF)和分配大小
- 释放时检查Red Zone完整性

## 编译和安装

### 依赖要求

- C++17兼容的编译器 (GCC 7+ 或 Clang 5+)
- POSIX兼容的系统 (Linux, macOS)
- pthread库

### 编译

```bash
# 编译所有目标
make

# 仅编译测试程序
make test_aallocator

# 调试版本
make debug

# 性能优化版本
make perf
```

### 运行测试

```bash
# 基本测试
make test

# 内存检查 (需要valgrind)
make memcheck

# 性能测试
make perf
```

### 系统安装

```bash
# 安装到系统目录
make install

# 卸载
make uninstall
```

## 使用方法

### C接口

```c
#include <aallocator/aallocator.h>

// 基本分配函数
void* ptr = aa_malloc(100);
aa_free(ptr);

// 其他函数
void* ptr2 = aa_calloc(10, sizeof(int));
void* ptr3 = aa_realloc(ptr2, 200);

// 边界检查
if (!aa_check_bounds(ptr)) {
    printf("边界被破坏!\n");
}

// 统计信息
aa_print_stats();
```

### C++接口

```cpp
#include <aallocator/aallocator.h>

using namespace aallocator;

AAllocator* allocator = AAllocator::Instance();

void* ptr = allocator->Malloc(100);
allocator->Free(ptr);

// 检查边界
bool ok = allocator->CheckBounds(ptr);

// 获取分配大小
size_t size = allocator->GetAllocatedSize(ptr);
```

## 配置参数

可以通过修改`aallocator.h`中的常量来调整配置：

```cpp
static const size_t kPageSize = 8192;        // 页面大小
static const size_t kMaxSmallSize = 1024;    // 小对象最大大小
static const size_t kNumSizeClasses = 64;    // 大小类别数量
static const size_t kRedZoneSize = 8;        // Red Zone大小
```

## 性能特征

- **小对象分配**: 通过线程本地缓存实现O(1)分配
- **大对象分配**: 直接从页面堆分配
- **空间开销**: 每个分配增加16字节(前后Red Zone)
- **时间开销**: 相比系统malloc增加约10-30%开销

## 调试功能

### 边界检查

```cpp
void* ptr = aa_malloc(100);
char* p = (char*)ptr;

// 这会破坏后置Red Zone
p[100] = 'X';

// 检测到破坏
if (!aa_check_bounds(ptr)) {
    printf("检测到越界写!\n");
}

// 释放时也会检查，如果发现破坏会abort
aa_free(ptr); // 可能会abort程序
```

### 统计信息

```cpp
aa_print_stats();
```

输出示例：
```
AAllocator Statistics:
  Total allocated: 1048576 bytes
  Total freed: 524288 bytes
  Net allocated: 524288 bytes
  Free pages: 128
  Unmapped pages: 0
```

## 测试用例

项目包含全面的测试套件：

- **基本功能测试**: malloc/free/realloc/calloc
- **边界检查测试**: 故意破坏边界并检测
- **线程安全测试**: 多线程并发分配
- **大对象测试**: 大内存块分配
- **性能测试**: 与系统malloc对比

## 限制和注意事项

1. **实验性质**: 这是实验性分配器，不建议在生产环境使用
2. **内存开销**: 每个分配增加16字节开销
3. **性能开销**: 相比系统malloc有一定性能损失
4. **边界检查**: 只能检测Red Zone被破坏，无法检测所有类型的内存错误
5. **线程清理**: 线程退出时缓存会自动清理

## 与tcmalloc的差异

| 特性 | tcmalloc | AAllocator |
|------|----------|------------|
| 越界检测 | 无 | Red Zone |
| 内存开销 | 最小 | +16字节/分配 |
| 性能 | 最高 | 中等 |
| 调试能力 | 基本 | 增强 |
| CPU模式 | 支持per-CPU | 仅per-thread |

## 文件结构

```
aallocator/
├── aallocator.h         # 主要头文件
├── aallocator.cc        # 主要实现
├── span.h               # Span类定义
├── span.cc              # Span类实现
├── page_heap.h          # PageHeap类定义  
├── page_heap.cc         # PageHeap类实现
├── thread_cache.h       # ThreadCache类定义
├── thread_cache.cc      # ThreadCache类实现
├── central_freelist.h   # CentralFreeList类定义
├── central_freelist.cc  # CentralFreeList类实现
├── test.cc              # 测试用例
├── Makefile             # 构建脚本
└── README.md            # 项目文档
```

## 开发和贡献

### 代码格式化

```bash
make format  # 使用clang-format格式化代码
```

### 静态分析

```bash
make analyze # 使用cppcheck进行静态分析
```

### 项目统计

```bash
make stats   # 显示代码统计信息
```

## 许可证

MIT License - 详见LICENSE文件

## 作者

此项目是基于Google tcmalloc设计的实验性实现，用于学习和研究目的。

---

**注意**: 这是一个实验性项目，主要用于学习tcmalloc原理和内存错误检测技术。在生产环境中，建议使用成熟的工具如AddressSanitizer、Valgrind或原版tcmalloc。

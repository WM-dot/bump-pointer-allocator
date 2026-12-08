# Bump Pointer Allocator（C 语言 bump 指针内存分配器）

一个用 C 语言实现的简易内存分配器学习项目，模拟 `malloc` / `free` 的核心机制：基于 **bump pointer（碰撞指针）** 的顺序分配，配合 **空闲块桶表（按块大小索引的散列表）** 实现内存回收与复用，并提供 **活跃块注册表** 用于追踪已分配内存。

适合操作系统 / 内存管理课程学习、理解 glibc malloc 背后的基本思想。

## 功能特性

- **Bump 分配**：在一块预先分配的内存池（`arena`）内通过移动游标顺序分配内存，O(1) 时间复杂度
- **内存复用**：释放的块按大小插入空闲链表桶表，下次分配时优先查找不小于请求大小的可复用块（best-fit 近似）
- **碎片拆分**：复用较大的空闲块时，自动将剩余部分作为新空闲块插回桶表
- **堆顶回退**：释放恰好位于堆顶的块时直接回退 bump 指针，避免产生碎片
- **8 / 16 字节对齐**：完整版支持 16 字节对齐（`ALIGN_UP` 宏）
- **活跃块注册表**（完整版）：按地址升序的双向链表，分配时自动登记、释放时自动注销，可查询任意地址是否落在活跃块内

## 目录结构

```
bump-pointer-allocator/
├── include/
│   └── active_registry.h        # 活跃块注册表接口
├── src/
│   ├── Pro_Bump_Pointer.c       # 基础版：bump 分配 + 空闲块复用（9 字节块头）
│   ├── bump_pointer_registry.c  # 完整版：16 字节对齐 + 活跃块自动注册
│   └── active_registry.c        # 注册表实现（双向有序链表）
├── tests/
│   └── demo_registry.c          # 集成测试：分配 → 释放 → 注册表注销
├── scripts/
│   └── run_verify.sh            # 一键编译运行验证脚本
├── LICENSE                      # MIT 开源协议
└── README.md
```

## 编译与运行

需要支持 C11 的编译器（`gcc` 推荐，完整版使用了 `_Alignas`）。

```bash
# 运行集成测试（完整版）
gcc -std=c11 -Iinclude tests/demo_registry.c src/active_registry.c -o demo
./demo

# 仅语法检查基础版
gcc -std=c11 -fsyntax-only src/Pro_Bump_Pointer.c
```

也可以直接运行一键验证脚本：

```bash
bash scripts/run_verify.sh
```

## 验证结果

已在 **VirtualBox / Ubuntu 22.04（gcc 12.3.0）** 实际编译运行通过（2026-12-08）：

```
=== 1. 基础版语法检查 src/Pro_Bump_Pointer.c ===
[OK] 基础版语法检查通过（有 2 个指针/整数隐式转换警告，见「已知限制」）

=== 2. 编译完整版集成测试 ===
[OK] 编译成功（无警告）

=== 3. 运行集成测试 demo ===
p1=0x...0030  p2=0x...0080      # bump_alloc 分配成功，地址 16 字节对齐
5cf...0080已占用                  # bump_free 时在注册表中命中并注销
5cf...0030已占用
[退出码] 0
```

## 核心 API

| 函数 | 说明 |
|---|---|
| `bump_allocator_init(arena)` | 初始化内存池起点与 bump 游标 |
| `create_free_block_table()` | 创建空闲块桶表（按块大小索引） |
| `bump_alloc(table, size)` | 分配内存：优先复用空闲块，否则 bump 分配 |
| `bump_free(table, ptr)` | 释放内存：插入空闲链表或回退 bump 指针 |
| `registry_create()` / `registry_destroy()` | 创建 / 销毁活跃块注册表 |
| `registry_insert_block()` / `registry_remove_block()` | 注册 / 注销活跃块 |
| `registry_find_block()` | 查询地址是否落在某个活跃块内 |

## 内存布局（完整版，16 字节块头）

```
[ flag(8B) | tail 指针(8B) | 用户数据 ... | 对齐填充 ]
                ↑ bump_alloc 返回的用户指针
```

- `flag`：块是否被占用
- `tail`：块结束地址，用于计算块大小与定位后邻块

## 已知限制

- 内存池大小固定（`MAXSIZE`，默认 10000 字节），不支持向操作系统动态申请扩展
- 空闲块查找从请求大小的桶开始线性向后扫描，极端情况下退化为 O(MAXSIZE)
- 基础版 `bump_alloc` 的复用路径存在类型混用问题（将块地址当作链表节点解引用），完整版已修正；基础版保留原样仅作教学对比
- 非线程安全，仅供学习使用

## License

[MIT](LICENSE) © 2026

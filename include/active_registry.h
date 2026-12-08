#ifndef ACTIVE_REGISTRY_H
#define ACTIVE_REGISTRY_H

/*
 * 活跃块注册表:按地址升序排列的双向链表。
 *
 * 与 Pro_Bump_Pointer 分配器配合使用:bump_alloc 返回的每个用户指针 block,
 * 其前 8 字节存放该块的 tail(结束地址),因此注册时可直接读出
 * size = *(unsigned long*)(block - 8) - block。
 */

typedef struct registry_node{
    unsigned long address;          /* 块起始地址(用户指针) */
    unsigned long size;             /* 块大小,取自块头元数据 */
    struct registry_node *prev;
    struct registry_node *next;
} registry_node, *registry_ptr;

/* 创建注册表(哨兵头节点)。失败返回 NULL。 */
registry_ptr registry_create(void);

/* 释放整条注册表,包括哨兵头节点。 */
void registry_destroy(registry_ptr head);

/*
 * 注册活跃块。地址必须 8 字节对齐;已在表中的地址会被拒绝。
 * size 自动从块前 8 字节的 tail 元数据读取。
 */
void registry_insert_block(registry_ptr head, void *block_addr);

/*
 * 查询 block_addr 是否落在某个活跃块 [address, address+size) 内。
 * found_node 为可选输出参数:想要命中的节点就传 &变量,
 * 只想知道结果就传 NULL。
 * 返回 1 命中,0 未命中。
 */
int registry_find_block(registry_ptr head, void *block_addr, registry_ptr *found_node);

/* 按地址注销活跃块(只释放注册表节点,不触碰块本身)。 */
void registry_remove_block(registry_ptr head, void *block_addr);

#endif /* ACTIVE_REGISTRY_H */

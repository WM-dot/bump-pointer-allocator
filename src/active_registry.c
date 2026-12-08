#include <stdio.h>
#include <stdlib.h>
#include "active_registry.h"

registry_ptr registry_create(void){
    registry_ptr head = (registry_ptr)malloc(sizeof(registry_node));
    if(head == NULL){
        return NULL;
    }
    head->address = 0;
    head->size = 0;
    head->prev = NULL;
    head->next = NULL;
    return head;
}

void registry_destroy(registry_ptr head){
    registry_ptr cursor = head;
    while(cursor != NULL){
        registry_ptr next = cursor->next;
        free(cursor);
        cursor = next;
    }
}

int registry_find_block(registry_ptr head, void *block_addr, registry_ptr *found_node){
    if(head == NULL){
        printf("活跃块注册表未初始化\n");
        return 0;
    }
    if(head->next == NULL){
        if(found_node != NULL){
            *found_node = NULL;
        }
        return 0;
    }
    registry_ptr cursor = head->next;
    unsigned long addr_value = (unsigned long)block_addr;
    while(cursor != NULL && cursor->address <= addr_value){
        /* 左闭右开区间 [address, address+size):
           相邻块的边界地址只属于后一个块 */
        if(cursor->address + cursor->size > addr_value){
            if(found_node != NULL){
                *found_node = cursor;
            }
            printf("%lx已占用\n", addr_value);
            return 1;
        }
        cursor = cursor->next;
    }
    if(found_node != NULL){
        *found_node = NULL;
    }
    return 0;
}

void registry_insert_block(registry_ptr head, void *block_addr){
    if(head == NULL){
        printf("活跃块注册表未初始化\n");
        return;
    }
    if((unsigned long)block_addr % 8 != 0){
        printf("请插入有效地址\n");
        return;
    }
    /* 查重(包含范围重叠)放在对齐检查之后,避免打印顺序混乱 */
    if(registry_find_block(head, block_addr, NULL) == 1){
        printf("该地址已在活跃块中,拒绝重复注册\n");
        return;
    }
    registry_ptr new_node = (registry_ptr)malloc(sizeof(registry_node));
    if(new_node == NULL){
        printf("活跃块初始化失败\n");
        return;
    }
    new_node->address = (unsigned long)block_addr;
    /* 块前 8 字节存放 tail(Pro_Bump_Pointer bump_alloc 写入),
       size = tail - address */
    new_node->size = *(unsigned long*)(new_node->address - 8) - new_node->address;

    registry_ptr cursor = head;
    while(cursor->next != NULL && cursor->address <= (unsigned long)block_addr){
        cursor = cursor->next;
    }
    if(cursor->next == NULL && cursor->address <= (unsigned long)block_addr){
        new_node->next = cursor->next;
        cursor->next = new_node;
        new_node->prev = cursor;
    }
    else{
        new_node->prev = cursor->prev;
        cursor->prev->next = new_node;
        new_node->next = cursor;
        cursor->prev = new_node;
    }
}

void registry_remove_block(registry_ptr head, void *block_addr){
    if(head == NULL){
        printf("活跃块注册表未初始化\n");
        return;
    }
    if(head->next == NULL){
        printf("不存在已占用的地址\n");
        return;
    }
    registry_ptr found_node = NULL;
    if(registry_find_block(head, block_addr, &found_node) == 0 || found_node == NULL){
        printf("活跃块删除失败\n");
    }
    else if(found_node->next == NULL){
        found_node->prev->next = NULL;
        free(found_node);
        found_node = NULL;
    }
    else{
        found_node->prev->next = found_node->next;
        found_node->next->prev = found_node->prev;
        free(found_node);
        found_node = NULL;
    }
}

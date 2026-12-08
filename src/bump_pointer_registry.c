#include<stdio.h>
#include<stdlib.h>
#define ALIGNMENT 16UL
#define HEADER_SIZE 16UL
#define ALIGN_UP(x) (((x)+ALIGNMENT -1 ) & ~(ALIGNMENT -1))
#define MAXSIZE 10000
_Alignas(16) char arena[MAXSIZE];
char*bump_cursor;
char*arena_start;

#include "active_registry.h"

/* 全局活跃块注册表:bump_alloc 登记的每一块都进表,bump_free 时注销 */
static registry_ptr active_registry = NULL;

static void register_active_block(void *addr){
    if(active_registry == NULL){
        active_registry = registry_create();
        if(active_registry == NULL){
            return;
        }
    }
    registry_insert_block(active_registry, addr);
}

/* 空闲链表节点：bucket 为桶头（按块大小计数），link 为链表节点（记录空闲块地址） */
typedef struct FreeBlockNode{
    char state;
    union meta {
        struct link{
            char*block_addr;
            struct FreeBlockNode*prev;
            struct FreeBlockNode*next;
        }link;

        struct bucket{
            unsigned free_count;
            struct FreeBlockNode*next;
        }bucket;
}meta;
}FreeBlockNode,*FreeBlockPtr;

/* 创建并初始化空闲块桶表（按块大小索引的散列表） */
FreeBlockPtr create_free_block_table(void){
    FreeBlockPtr table=(FreeBlockPtr)malloc(sizeof(FreeBlockNode)*(MAXSIZE+1));
    if(table==NULL){
        printf("分配Hash表失败\n");
        exit(1);
    }
    FreeBlockPtr init_ptr=table;
    for(int i=0;i<MAXSIZE+1;i++){
        init_ptr->state=0;
        init_ptr->meta.bucket.free_count=0;
        init_ptr->meta.bucket.next=NULL;
        init_ptr++;
    }
    return table;
}

/* 把释放掉的内存块插入对应大小的空闲链表（尾插） */
void insert_free_block(FreeBlockPtr free_table,char*block_ptr){
    if(block_ptr==NULL){
        printf("插入非法\n");
        exit(1);
    }
    unsigned long block_size=*(unsigned long*)(block_ptr-8)-(unsigned long)block_ptr;
    FreeBlockPtr bucket_head=(&free_table[block_size]);
    FreeBlockPtr cursor=bucket_head->meta.bucket.next;

    FreeBlockPtr new_node=(FreeBlockPtr)malloc(sizeof(FreeBlockNode));
    if(new_node==NULL){
        printf("free存入失败\n");
        return;
    }
    free_table[block_size].meta.bucket.free_count+=1;
    new_node->state=1;
    new_node->meta.link.block_addr=block_ptr;
    unsigned long*meta_ptr=(unsigned long*)(new_node->meta.link.block_addr-HEADER_SIZE);
    meta_ptr[0]=0;

    new_node->meta.link.prev=NULL;
    new_node->meta.link.next=NULL;

    FreeBlockPtr tail_ptr;

    if(cursor==NULL){
        new_node->meta.link.next=bucket_head->meta.bucket.next;
        bucket_head->meta.bucket.next=new_node;
        new_node->meta.link.prev=bucket_head;
        return;
    }
    while(cursor!=NULL){
        tail_ptr=cursor;
        cursor=cursor->meta.link.next;
    }

    new_node->meta.link.next=tail_ptr->meta.link.next;
    tail_ptr->meta.link.next=new_node;
    new_node->meta.link.prev=tail_ptr;


}

/* 从空闲链表中查找一个不小于 size 的可复用块，并尝试拆分剩余碎片 */
void* realloc_free_block(FreeBlockPtr free_table,unsigned long size){
    unsigned long bucket_size=size;
    do{
        if(bucket_size>MAXSIZE){
            printf("没有可重利用的空间匹配给%lu位",bucket_size);
            return NULL;
        }

    }while(free_table[bucket_size++].meta.bucket.free_count==0);
    --bucket_size;
    free_table[bucket_size].meta.bucket.free_count-=1;
    FreeBlockPtr chosen_node=free_table[bucket_size].meta.bucket.next;
    free_table[bucket_size].meta.bucket.next=chosen_node->meta.link.next;
    if(chosen_node->meta.link.next!=NULL){
        chosen_node->meta.link.next->meta.link.prev=&free_table[bucket_size];
    }
    //碎片是否可重分配
    char *block_addr=chosen_node->meta.link.block_addr;
    unsigned long *tail_meta=(unsigned long*)(block_addr-8);
    unsigned long old_tail=*tail_meta;
    unsigned long aligned_end=(unsigned long)ALIGN_UP((unsigned long)block_addr+size);
    unsigned remainder=*tail_meta-aligned_end;
    if(remainder<=16 || aligned_end>=*tail_meta){
        printf("地址%p碎片不可重利用\n",block_addr);
        free(chosen_node);
        block_addr[-16]=1;
        return block_addr;
    }
    FreeBlockPtr fragment_node=(FreeBlockPtr)malloc(sizeof(FreeBlockNode));
    if(fragment_node==NULL){
        printf("碎片指针分配失败\n");
        block_addr[-16]=1;
        free(chosen_node);
        return block_addr;
    }
    fragment_node->state=1;
    fragment_node->meta.link.block_addr=(char*)(aligned_end+16);
    fragment_node->meta.link.block_addr[-16]=0;
    *tail_meta=(unsigned long)(block_addr+size);
    tail_meta=(unsigned long*)(fragment_node->meta.link.block_addr-8);
    *tail_meta=old_tail;
    insert_free_block(free_table,fragment_node->meta.link.block_addr);
    free(fragment_node);
    free(chosen_node);
    block_addr[-16]=1;
    return (void*)block_addr;
}    

/* 初始化 bump 分配器的内存池起点和当前指针 */
void bump_allocator_init(char *arena_ptr){
    if(arena_ptr==NULL){
        printf("初始分配失败\n");
        return;
    }
    arena_start=arena_ptr;
    bump_cursor=arena_ptr;
}

/* 分配内存：优先从空闲链表复用，否则用 bump 指针顺序分配 */
void* bump_alloc(FreeBlockPtr free_table,unsigned long size){
    if(size>MAXSIZE){
        return NULL;
    }
    void*block_addr=realloc_free_block(free_table,size);
    if(block_addr!=NULL){
        register_active_block(block_addr);
        return block_addr;
    }
    unsigned long aligned_end=ALIGN_UP((unsigned long)bump_cursor+size+16);
    if(aligned_end>(unsigned long)(arena_start+MAXSIZE)){
        printf("分配空间不足\n");
        return 0;
    }
    ((unsigned long*)bump_cursor)[0]=1;
    char*block_tail=bump_cursor+size+16;
    char*block_head=bump_cursor+16;
    *(unsigned long*)(bump_cursor+8)=(unsigned long)block_tail;
    bump_cursor=(char*)ALIGN_UP((unsigned long)block_tail);
    register_active_block((void*)block_head);
    return (void*)block_head;
}

/* 释放内存：从注册表注销；若不是堆顶块则插入空闲链表，否则回退 bump 指针 */
void bump_free(FreeBlockPtr free_table,void*block_ptr){
    if(block_ptr==NULL){
        printf("释放失败\n");
        return;
    }
    if(active_registry!=NULL){
        registry_remove_block(active_registry,block_ptr);
    }
    char*block=(char*)block_ptr;
    char *next_block= (char*)ALIGN_UP(*(unsigned long*)(block-8));
    if(next_block!=bump_cursor){
        insert_free_block(free_table,block);
        return;
    }
    bump_cursor=block-16;
    ((unsigned long*)bump_cursor)[0]=0;
    return;
}

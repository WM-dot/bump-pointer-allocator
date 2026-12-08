#include<stdio.h>
#include<stdlib.h>
#define MAXSIZE 10000

/* bump 分配器的内存池与游标 */
char arena[MAXSIZE];
char*bump_cursor;
char*arena_start;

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

/* 把释放掉的内存块插入对应大小的空闲链表 */
void insert_free_block(FreeBlockPtr free_table,char*block_ptr){
    if(block_ptr==NULL){
        printf("插入非法\n");
        exit(1);
    }
    unsigned long block_size=*(unsigned long*)(block_ptr-8)-(unsigned long)block_ptr;
    free_table[block_size].meta.bucket.free_count+=1;
    FreeBlockPtr tail_ptr=&free_table[block_size];

    FreeBlockPtr new_node=(FreeBlockPtr)malloc(sizeof(FreeBlockNode));
    if(new_node==NULL){
        printf("free存入失败\n");
        return;
    }
    new_node->state=1;
    new_node->meta.link.block_addr=block_ptr;
    char*meta_ptr=new_node->meta.link.block_addr-9;
    meta_ptr[0]=0;

    new_node->meta.link.prev=NULL;
    new_node->meta.link.next=NULL;

    while(tail_ptr->meta.bucket.next!=NULL){
        tail_ptr++;
    }
    new_node->meta.link.next=tail_ptr->meta.link.next;
    new_node->meta.link.prev=tail_ptr;

}

/* 从空闲链表中查找一个不小于 size 的可复用块，并尝试拆分剩余碎片 */
void* realloc_free_block(FreeBlockPtr free_table,unsigned long size){
    unsigned long bucket_size=size;

    while(free_table[bucket_size++].meta.bucket.free_count==0);
    --bucket_size;
    if(bucket_size>MAXSIZE){
        printf("没有可重利用的空间匹配给%lu位",bucket_size);
        return NULL;
    }
    free_table[bucket_size].meta.bucket.free_count-=1;
    FreeBlockPtr chosen_node=free_table[bucket_size].meta.bucket.next;
    free_table[bucket_size].meta.bucket.next=chosen_node->meta.link.next;
    if(chosen_node->meta.link.next!=NULL){
        chosen_node->meta.link.next->meta.link.prev=&free_table[bucket_size];
    }
    //碎片是否可重分配
    char *block_addr=chosen_node->meta.link.block_addr;
    unsigned long *tail_meta=(unsigned long*)(block_addr-8);
    unsigned remainder=*tail_meta-((unsigned long)(block_addr+size+7)&-7);
    unsigned usable_size=remainder-9;
    if(remainder<=9){
        printf("地址%p碎片不可重利用\n",block_addr);
        return block_addr;
    }
    FreeBlockPtr fragment_node=(FreeBlockPtr)malloc(sizeof(FreeBlockNode));
    if(fragment_node==NULL){
        printf("碎片指针分配失败\n");
        return block_addr;
    }
    fragment_node->state=1;
    fragment_node->meta.link.block_addr=(unsigned long)block_addr+size+7&-7;
    tail_meta=(unsigned long*)(fragment_node->meta.link.block_addr-8);
    *tail_meta=fragment_node->meta.link.block_addr+remainder;
    insert_free_block(free_table,fragment_node->meta.link.block_addr);
    free(chosen_node);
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
    FreeBlockPtr reused_node=realloc_free_block(free_table,size);
    if(reused_node!=NULL){
        return reused_node->meta.link.block_addr;
    }
    if((unsigned long)bump_cursor+9+size+7&-7>MAXSIZE){
        printf("分配空间不足\n");
        return 0;
    }
    bump_cursor[0]=1;
    char*block_tail=bump_cursor+size+9;
    char*block_head=bump_cursor+9;
    *(unsigned long*)(bump_cursor+1)=(unsigned long)block_tail;
    bump_cursor=(char*)((unsigned long)(block_tail+7)&-7);
    return (void*)block_head;
}

/* 释放内存：若后邻块已占用则插入空闲链表，否则回退 bump 指针 */
void bump_free(FreeBlockPtr free_table,void*block_ptr){
    if(block_ptr==NULL){
        printf("释放失败\n");
        return;
    }
    char*block=(char*)block_ptr;
    char* next_block=(char*)(*(unsigned long*)(block-8)+7&-7);
    if(next_block[0]!=0){
        insert_free_block(free_table,block);
        return;
    }
    bump_cursor=block-9;
    bump_cursor[0]=0;
}

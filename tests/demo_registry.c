/* 集成测试:驱动真实的 bump pointer 分配器,验证注册表自动登记/注销 */
#include "../src/bump_pointer_registry.c"

int main(){
    bump_allocator_init(arena);
    FreeBlockPtr table = create_free_block_table();

    void *p1 = bump_alloc(table, 0x40);
    void *p2 = bump_alloc(table, 0x80);
    printf("p1=%p  p2=%p\n", p1, p2);

    /* bump_alloc 内部已自动注册;bump_free 时应能看到注册表注销记录 */
    bump_free(table, p2);
    bump_free(table, p1);

    registry_destroy(active_registry);
    free(table);
    return 0;
}

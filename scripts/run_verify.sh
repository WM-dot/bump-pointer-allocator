#!/bin/bash
# bump-pointer-allocator 一键编译运行验证脚本（在仓库根目录执行 bash scripts/run_verify.sh）
cd "$(dirname "$(readlink -f "$0")")/.."
{
echo "=== 编译环境 ==="
gcc --version | head -1
echo ""
echo "=== 1. 编译完整版集成测试 ==="
if gcc -std=c11 -Iinclude tests/demo_registry.c src/active_registry.c -o demo; then
    echo "[OK] 编译成功"
fi
echo ""
echo "=== 2. 运行集成测试 demo ==="
./demo
echo "[退出码] $?"
rm -f demo
} 2>&1 | tee verify_output.log

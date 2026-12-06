#!/bin/bash
set -euo pipefail

# 檢查交叉編譯工具鏈
check_cross_compiler() {
    if ! command -v aarch64-linux-gnu-gcc &> /dev/null; then
        echo "⚠️  WARNING: gcc-aarch64-linux-gnu not found"
        echo "   Please install: sudo apt install gcc-aarch64-linux-gnu"
        return 1
    fi
    return 0
}

# 是否清理舊編譯產物
CLEAN_BUILD=""
TARGET_PLATFORM="${1:-ubuntu}"

if [ "$TARGET_PLATFORM" = "clean" ] || [ "$TARGET_PLATFORM" = "-c" ]; then
    CLEAN_BUILD="clean"
    TARGET_PLATFORM="${2:-ubuntu}"
fi

case "$TARGET_PLATFORM" in
    ubuntu|rpi|all)
        ;;
    *)
        echo "Usage: ./build.sh [ubuntu|rpi|all]"
        exit 2
        ;;
esac

if [ "$CLEAN_BUILD" = "clean" ]; then
    echo "[INFO] Clean build mode enabled"
    make clean
else
    echo "[INFO] Incremental build mode"
fi

echo "========================================"
echo "  Starting Multi-Platform Build System"
echo "========================================"

# 1. 編譯 Ubuntu 版本
if [ "$TARGET_PLATFORM" = "ubuntu" ] || [ "$TARGET_PLATFORM" = "all" ]; then
    echo "[Ubuntu] Building for Ubuntu (x86_64)..."
    make PLATFORM=ubuntu clean
    make PLATFORM=ubuntu -j"$(nproc)"
    echo "✓ Done: ModuleTest_ubuntu created."
    echo ""
fi

# 2. 編譯 Raspberry Pi 4B 版本
if [ "$TARGET_PLATFORM" = "rpi" ] || [ "$TARGET_PLATFORM" = "all" ]; then
    echo "[Raspberry Pi] Building for RPi 4B (AArch64)..."
    if check_cross_compiler; then
        make PLATFORM=rpi clean
        make PLATFORM=rpi -j"$(nproc)"
        echo "✓ Done: ModuleTest_rpi created."
    else
        echo "⚠️  Skipping Raspberry Pi build - toolchain not installed"
        exit 1
    fi
    echo ""
fi

echo ""
echo "========================================"
echo "  Build process finished"
echo "========================================"
ls -F ModuleTest_* 2>/dev/null || true
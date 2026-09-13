# AI Coding Agent Instructions - Firmware_system 優化指南

## 📋 項目概述

**互動式命令行測試應用程式** - 支持 Ubuntu 和 Raspberry Pi 4B 的多平台 C 語言韌體系統。

- 🏗️ **架構**：模塊化設計（math_utils, sample 測試模塊）
- 🔧 **構建系統**：Makefile + shell 腳本（支持 debug/release/asan 模式）
- 🎯 **目標平台**：Ubuntu (x86_64) 和 Raspberry Pi 4B (AArch64)

---

## 🚀 快速開始命令

```bash
# 查看項目版本信息
cat include/version.h

# 構建（Ubuntu 本機編譯）
make PLATFORM=ubuntu BUILD=debug -j$(nproc)
make PLATFORM=ubuntu BUILD=release -j$(nproc)

# 交叉編譯（Raspberry Pi）- 需先安裝: sudo apt install gcc-aarch64-linux-gnu
make PLATFORM=rpi BUILD=debug -j$(nproc)

# 一鍵構建所有平台
chmod +x build.sh && ./build.sh

# 清理構建文件
make clean

# 運行本地測試
./ModuleTest_ubuntu
```

---

## 🔴 優化任務優先級 (P0-P2)

### **P0 (高優先級 - 必須修復的 Bug)**

#### 1. **version.h 語法錯誤** ⚠️
**文件**: [include/version.h](include/version.h#L8-L15)  
**問題**: 條件編譯邏輯不完整（懸空 #else，缺少 #endif）  
**修復方式**：
- 檢查 #if / #else / #endif 配對
- 驗證編譯無警告：`make PLATFORM=ubuntu BUILD=debug 2>&1 | grep -i warning`

#### 2. **sample.h 頭檔案保護錯誤**
**文件**: [test/sample/sample.h](test/sample/sample.h#L5)  
**問題**: `#endif` 後的註釋為 `MATH_UTILS_H`（應為 `SAMPLE_H`）  
**修復**: 更正註釋以匹配檔案名稱

#### 3. **command.h 聲明與實現不匹配**
**文件**: [include/command.h](include/command.h) vs [test/math/math_utils.c](test/math/math_utils.c#L18)  
**問題**: 函數簽名不一致（參數類型）  
**修復**: 同步聲明和實現

#### 4. **死代碼移除**
**文件**: [main.c](main.c#L195-L220)  
**問題**: `SwitchTest()` 函數完全被註釋  
**修復**: 刪除或重新激活（建議刪除以保持代碼清晰）

---

### **P1 (中優先級 - 編譯和構建效率)**

#### 5. **增強編譯警告旗標**
**文件**: [Makefile](Makefile#L28)  
**當前**: 僅 `-Wall`  
**改進為**:
```makefile
CFLAGS := -Wall -Wextra -Wpedantic -Wundef
CFLAGS += -std=c99 -fstack-protector-strong
CFLAGS += -Wwrite-strings -Wconversion -Wshadow
CFLAGS += -Wstrict-prototypes -Wmissing-prototypes
```
**收益**: 編譯時發現潛在 bug，提升代碼質量

#### 6. **支持增量編譯**
**文件**: [build.sh](build.sh#L12-L15)  
**問題**: 每次都執行 `make clean`，無法增量編譯  
**改進**:
```bash
# 新增增量編譯選項
./build.sh          # 增量編譯
./build.sh clean    # 完全清理後編譯
```
**收益**: 大型項目編譯速度提升 70-80%

---

### **P2 (低優先級 - 代碼整理和可維護性)**

#### 7. **刪除未使用的 test/Makefile**
**文件**: [test/Makefile](test/Makefile)  
**狀態**: 未被主 Makefile 集成，是死代碼  
**建議**: 刪除或重新集成

#### 8. **刪除空配置文件**
**文件**: [configs/modules.cfg](configs/modules.cfg)  
**狀態**: 空文件且從未使用  
**建議**: 刪除或定義模塊配置語法

#### 9. **創建清晰的模塊接口**
**建議**: 新建 `test/test_module.h` 統一暴露 test 模塊接口，避免 main.c 直接 include 實現文件

#### 10. **改進交叉編譯工具鏈檢查**
**文件**: [build.sh](build.sh) 和 [clean.sh](clean.sh)  
**改進**: 檢查 `aarch64-linux-gnu-gcc` 是否已安裝

---

## 📊 代碼質量標準

### 編譯規則
- ✅ **必須無警告**: 所有代碼應在最高警告級別下編譯無誤
- ✅ **支持 ASAN**: `make BUILD=asan` 應檢測到內存問題
- ✅ **跨平台**：同時驗證 Ubuntu 和 RPI 編譯

### 代碼風格
- ✅ 使用 Doxygen 風格註釋（如 main.c 中 `@file`, `@brief` 等）
- ✅ 函數參數應有明確的 prototypes
- ✅ 頭檔案保護應正確（`#ifndef`, `#define`, `#endif`）

### 測試
- ✅ 運行編譯的可執行文件進行功能測試
- ✅ 使用 ASAN 檢測內存洩漏：`./ModuleTest_ubuntu`
- ✅ 跨平台驗證（若有 Pi，測試 RPI 版本）

---

## 🎯 常見優化場景

### 場景 1: 快速修復所有編譯警告
```bash
# 1. 檢查編譯警告
make PLATFORM=ubuntu BUILD=debug 2>&1 | grep -i warning

# 2. 根據警告逐一修復源文件
# 3. 重新編譯驗證
make PLATFORM=ubuntu BUILD=debug clean && make PLATFORM=ubuntu BUILD=debug -j$(nproc)
```

### 場景 2: 從高警告級別開始
```bash
# 臨時使用更高級別的警告測試
make PLATFORM=ubuntu EXTRA_CFLAGS="-Wextra -Wpedantic -Wshadow -Wstrict-prototypes"
```

### 場景 3: 整合遠程優化建議
當要求"優化程式代碼"時：
1. 檢查 [include/](include/) 中所有頭檔案的語法
2. 驗證所有函數聲明與定義的一致性
3. 移除死代碼和未使用變數
4. 更新編譯旗標並重新測試

---

## 📁 關鍵文件位置

| 路徑 | 用途 | 優先級 |
|------|------|--------|
| [Makefile](Makefile) | 構建系統核心 | P0 |
| [include/version.h](include/version.h) | 版本和編譯配置 | P0 ⚠️ 有 bug |
| [test/math/math_utils.c](test/math/math_utils.c) | 數學模塊實現 | P1 |
| [test/sample/sample.h](test/sample/sample.h) | 樣本模塊接口 | P0 ⚠️ 有 bug |
| [build.sh](build.sh) | 快速構建腳本 | P1 |
| [README.md](README.md) | 項目文檔 | 參考 |

---

## ⚡ 優化檢查清單

使用此清單指導優化工作（按優先級順序）：

- [ ] **P0.1** - 修復 version.h 語法錯誤
- [ ] **P0.2** - 修正 sample.h 頭檔案保護
- [ ] **P0.3** - 同步 command.h 聲明與實現
- [ ] **P0.4** - 刪除 main.c 中的 SwitchTest() 死代碼
- [ ] **P1.1** - 增強 Makefile 編譯警告旗標
- [ ] **P1.2** - 支持 build.sh 增量編譯模式
- [ ] **P2.1** - 移除未使用的 test/Makefile
- [ ] **P2.2** - 清理空的 configs/modules.cfg
- [ ] **P2.3** - 創建統一的測試模塊接口

---

## 🔗 相關資源

- 📖 [README.md](README.md) - 構建和安裝說明
- 🛠️ [Makefile](Makefile) - 完整構建配置
- 📝 [include/define.h](include/define.h) - 項目常數定義

---

## 💡 與 AI 代理的對話示例

**用戶**: "優化 main.c 中的代碼"
→ 代理應參考 [P0 優先級](#p0-高優先級---必須修復的-bug) 和 [代碼質量標準](#代碼質量標準) 章節

**用戶**: "加快編譯速度"
→ 代理應提議 [支持增量編譯](#6-支持增量編譯) 並修改 build.sh

**用戶**: "修復所有編譯警告"
→ 代理應首先 [增強編譯旗標](#5-增強編譯警告旗標)，然後系統性地修復每個警告

---

**最後更新**: 2026-09-13  
**維護者**: Louis Wang

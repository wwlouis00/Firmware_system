# ------------------------------------------------------------
#  Project Build System - Multi-Platform Version
#  Supports: Ubuntu (x86_64) & Raspberry Pi 4B (AArch64)
# ------------------------------------------------------------

TOPDIR := $(CURDIR)
export TOPDIR

# 基礎檔名
TARGET_BASE ?= ModuleTest
# 編譯模式: debug, release, asan
BUILD       ?= debug
# 目標平台: ubuntu, rpi
PLATFORM    ?= ubuntu

# ------------------------------------------------------------
# 平台選擇與編譯器設定
# ------------------------------------------------------------
ifeq ($(PLATFORM),rpi)
    # 樹莓派 4B (64位元) 交叉編譯器
    # 請先執行 sudo apt install gcc-aarch64-linux-gnu 安裝
	CC     := aarch64-linux-gnu-gcc
	TARGET := $(TARGET_BASE)_rpi
else ifeq ($(PLATFORM),ubuntu)
    # 預設 Ubuntu 本地編譯器
	CC     := gcc
	TARGET := $(TARGET_BASE)_ubuntu
else
	$(error PLATFORM must be 'ubuntu' or 'rpi')
endif

# ------------------------------------------------------------
# 編譯旗標設定
# ------------------------------------------------------------
CFLAGS := -Wall -Wextra -Wpedantic -Wundef
CFLAGS += -std=c99 -fstack-protector-strong
CFLAGS += -Wwrite-strings -Wconversion -Wshadow
CFLAGS += -Wstrict-prototypes -Wmissing-prototypes
LDFLAGS :=

ifeq ($(BUILD), release)
	CFLAGS += -O2 -DNDEBUG
else ifeq ($(BUILD), asan)
	CFLAGS += -fsanitize=address,undefined -g -O0 -DDEBUG
	LDFLAGS += -fsanitize=address,undefined
else
	CFLAGS += -g -O0 -DDEBUG
endif

# ------------------------------------------------------------
# 自動掃描目錄與檔案 (Auto-discovery)
# ------------------------------------------------------------
# 取得 test 目錄下的所有子目錄名稱
TEST_SUB_DIRS := $(patsubst %/,%,$(sort $(dir $(wildcard test/*/*.c))))

# 原始碼與標頭檔目錄
SRC_DIRS := . test $(TEST_SUB_DIRS)
INC_DIRS := . test include $(TEST_SUB_DIRS)

# 自動抓取所有 .c 檔並轉換成 .o 檔名
SRCS     := $(foreach d,$(SRC_DIRS),$(wildcard $(d)/*.c))
# Objects live in a per-platform/per-mode build dir so switching
# PLATFORM or BUILD never reuses stale objects from another config.
BUILD_DIR := build/$(PLATFORM)-$(BUILD)
OBJS     := $(patsubst %.c,$(BUILD_DIR)/%.o,$(SRCS))
DEPS     := $(OBJS:.o=.d)

# 加入 -I 旗標以搜尋標頭檔
CPPFLAGS := $(addprefix -I,$(INC_DIRS))
GIT_VERSION := $(shell git describe --tags --always --dirty 2>/dev/null || echo unknown)
CPPFLAGS += -DBUILD_INFO=\"$(GIT_VERSION)\"

# ------------------------------------------------------------
# 編譯規則
# ------------------------------------------------------------
.PHONY: all clean help smoke test analyze format

# 預設目標
all: $(TARGET)

smoke: $(TARGET)
	@./$(TARGET) --suite smoke

test: $(TARGET)
	@if [ "$(PLATFORM)" != "ubuntu" ]; then \
		echo "CLI tests can only run on the native Ubuntu target"; \
		exit 1; \
	fi
	@sh test/cli_tests.sh ./$(TARGET)

# 連結 (Linking)
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^
	@echo "------------------------------------------------"
	@echo "  Build Success: $(TARGET)"
	@echo "  Platform:      $(PLATFORM)"
	@echo "  Compiler:      $(CC)"
	@echo "------------------------------------------------"

# 編譯 (Compiling .c to .o, with automatic header dependency tracking)
$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(CPPFLAGS) -MMD -MP -c $< -o $@

-include $(DEPS)

# ------------------------------------------------------------
# 清除暫存檔 (只清除目前平台產出的檔案)
# ------------------------------------------------------------
clean:
	@echo "Cleaning all objects and binaries..."
	@$(RM) -r build
	@$(RM) $(foreach d,$(SRC_DIRS),$(wildcard $(d)/*.o) $(wildcard $(d)/*.d))
	@$(RM) ModuleTest ModuleTest_ubuntu ModuleTest_rpi

# ------------------------------------------------------------
# 使用說明
# ------------------------------------------------------------
help:
	@echo "Professional Makefile Usage:"
	@echo "  make PLATFORM=ubuntu   - 編譯 Ubuntu 執行檔 (ModuleTest_ubuntu)"
	@echo "  make PLATFORM=rpi      - 編譯樹莓派 執行檔 (ModuleTest_rpi)"
	@echo "  make BUILD=release     - 開啟 O2 優化"
	@echo "  make PLATFORM=ubuntu test - 執行 CLI 回歸測試"
	@echo "  make clean             - 清除所有產出物"
analyze:
	@command -v cppcheck >/dev/null || { echo "cppcheck not installed: sudo apt install cppcheck"; exit 1; }
	cppcheck --enable=warning,style,performance,portability --std=c99 \
		--suppress=missingIncludeSystem $(addprefix -I,$(INC_DIRS)) main.c test

format:
	@command -v clang-format >/dev/null || { echo "clang-format not installed: sudo apt install clang-format"; exit 1; }
	clang-format -i main.c include/*.h test/math/*.[ch] test/suite/*.[ch]

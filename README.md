# Interactive Command-Based Test Application

## Overview
This project is an **interactive command-based test application** written in C. It supports multi-platform execution, allowing you to run the same codebase on both a local Ubuntu machine and a Raspberry Pi 4B (ARM64).


## Features
- Multi-platform support: **Ubuntu (x86_64)** and **Raspberry Pi 4B (AArch64)**.
- Interactive command-line interface with extensible command table.
- Modular design: Math operations, system info, and Linux environment tests.
- Support for both Desktop and Embedded testing modes.


## Build Information
- **Author:** Louis Wang  
- **Date:** 2026-02-18  
- **Versioning:** Managed via `version.h`  
- **Platforms:** Ubuntu (Native), Raspberry Pi 4B (Cross-compiled)


## Build & Installation

### Automated Diagnostics

Run the smoke suite and return a process exit code:

```bash
./ModuleTest_ubuntu --suite smoke
./ModuleTest_ubuntu --suite stress
./ModuleTest_ubuntu --suite smoke --json
./ModuleTest_ubuntu --suite smoke --log report.json
./ModuleTest_ubuntu --suite smoke --json --log report.json
./ModuleTest_ubuntu --suite smoke --config configs/modules.cfg
make PLATFORM=ubuntu smoke
make PLATFORM=ubuntu test
```

`--json` 會在標準輸出產生純 JSON；若同時指定 `--log`，也會將相同報告寫入檔案。測試工具本身的訊息不會混入 JSON。

`smoke` 執行快速檢查：系統／CPU、記憶體、目前工作目錄所在檔案系統容量、暫存檔讀寫、網路介面、uptime、CPU load 與可用的 thermal sensor；不執行壓力測試。`stress` 才會執行 CPU 與記憶體負載測試。每項結果附有執行時間；平台不支援的檢查會標示為 `SKIP`。JSON 報告包含主機名稱、程式版本、UTC 時間戳與整體結果。

`configs/modules.cfg` 可調整套件測項及壓力測試預設值。設定檔中的預設最大值為 300 秒、4 個 CPU workers；程式另有 600 秒、8 個 CPU workers 的硬上限。記憶體使用量最多為可用記憶體的 25%，設定檔預設絕對上限為 1 GB，程式硬上限為 2 GB。程式會同時參考 Linux cgroup 記憶體限制。可透過 `--config <path>` 或 `FIRMWARE_TEST_CONFIG` 指定設定檔。

Exit codes:

* `0`: all executed tests passed
* `1`: one or more tests failed
* `2`: invalid arguments/configuration or report write failure

### Ubuntu Build

安裝必要工具：

```bash
sudo apt update
sudo apt install build-essential python3 stress-ng
```

預設直接編譯 Ubuntu 版本：

```bash
chmod +x build.sh
./build.sh ubuntu
make PLATFORM=ubuntu test
```

產物會直接寫入專案根目錄：

* `ModuleTest_ubuntu`
* 或使用 `make`：

```bash
make PLATFORM=ubuntu
```


### 1. Prerequisites (For Cross-Compilation)
If you want to build for Raspberry Pi 4B on your Ubuntu machine, you must install the ARM64 cross-compiler:

```bash
sudo apt update
sudo apt install gcc-aarch64-linux-gnu
```

### 2. Fast Build (Using Shell Script)

We provide a `build.sh` to compile both platforms at once:

```bash
chmod +x build.sh
./build.sh
```

This will generate:

* `ModuleTest_ubuntu`: Executable for your PC.
* `ModuleTest_rpi`: Executable for Raspberry Pi 4B.

### 3. Manual Build (Using Makefile)

You can build for a specific platform using the `PLATFORM` variable:

* **For Ubuntu:**
```bash
make PLATFORM=ubuntu clean
make PLATFORM=ubuntu
```


* **For Raspberry Pi 4B:**
```bash
make PLATFORM=rpi clean
make PLATFORM=rpi
```

## Deployment to Raspberry Pi

1. **Transfer the binary to RPi:**
```bash
scp ./ModuleTest_rpi pi@<your_rpi_ip>:~/
```


2. **Run on RPi:**
```bash
ssh pi@<your_rpi_ip>
chmod +x ModuleTest_rpi
./ModuleTest_rpi
```

## Command Table

| Command | Description | Example |
| --- | --- | --- |
| `.HELP` | Show available commands | `.HELP` |
| `.MATH` | Perform math operations (a + b, a*b) | `.MATH 10 20` |
| `.PWD` | Print the current working directory | `.PWD` |
| `.TIME` | Print the current local time | `.TIME` |
| `.MEM` | Show total, available, and swap memory | `.MEM` |
| `.STRESS` | Run CPU and memory stress test | `.STRESS 10 1 128` |
| `.SMOKE` | Run the automated smoke suite | `.SMOKE` |
| `.LS` | List files in current directory (RPi) | `.LS` |
| `.INFO` | Show build date and version | `.INFO` |
| `.EXIT` | Terminate the application | `.EXIT` |

### Stress Test

```text
.STRESS
.STRESS 30
.STRESS 30 2 256
```

參數依序為：持續秒數、CPU worker 數量、記憶體 MB；實際上限取設定檔限制與程式硬上限中較嚴格者，並受可用記憶體及線上 CPU 數量限制：

* 預設：10 秒、1 個 CPU worker、128 MB
* 程式硬上限：600 秒、8 個 CPU workers、2 GB
* 記憶體至少 16 MB，且不得超過可用記憶體的 25%

樹莓派執行前請安裝：

```bash
sudo apt update
sudo apt install stress-ng
```


## Project Structure

* `main.c`: Core logic, command dispatcher, and UI loop.
* `test/math/`: Math utility functions and handlers.
* `test/suite/`: Configurable system diagnostics and report generation.
* `include/`: Common definitions and versioning.
* `Makefile`: Multi-platform build system.
* `build.sh`: Platform-selectable build script.

## Author

Louis Wang
## Build improvements

- Objects are built under `build/<platform>-<mode>/`, so switching
  `PLATFORM` or `BUILD` never reuses stale objects.
- Header dependencies are tracked automatically (`-MMD -MP`):
  touching a header rebuilds only what depends on it.
- `.INFO` shows the git version (`git describe`) baked in at build time.
- `make analyze` runs cppcheck, `make format` runs clang-format
  (style in `.clang-format`).

## Module tests: I2C / GPIO

- `.I2C [bus]` scans `/dev/i2c-<bus>` for responding devices.
- `.GPIO [chip]` reports `/dev/gpiochip<chip>` name/label/line count.
- Without the hardware both report `[SKIP]`, so one binary works on a
  dev PC and on the target board.

## Docker

```bash
docker compose build
docker compose run --rm firmware          # runs the smoke suite
PLATFORM=rpi docker compose build         # cross-compile for Raspberry Pi
```

The image is a two-stage build: compile + CLI tests in the build stage,
only the binary and `configs/` in the runtime stage. Uncomment the
`devices:` block in `docker-compose.yml` to pass real I2C/GPIO hardware
into the container.

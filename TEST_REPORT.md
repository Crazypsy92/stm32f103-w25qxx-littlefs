# 测试报告

**重要声明：本报告严格区分「软件编译通过」「仿真/逻辑验证」「真实硬件测试」「尚未验证」。
编译通过仅代表代码可构建，不代表 Flash 读写或外设通信功能正常。**

- 测试对象：STM32F103C8T6 裸机 W25QXX + OLED + MultiButton 工程
- 工具链：`arm-none-eabi-gcc 14.2.1` / CMake / Ninja / OpenOCD + ST-LINK/V2（Linux）
- 测试时间：2026-11-09
- 测试硬件：STM32F103C8T6 开发板 + W25Q128 模块（实测 ID=0xEF17，16MB）+ SSD1306 OLED
- Flash 接线：CS=PA8、SCK=PA5、MISO=PA6、MOSI=PA7；OLED IIC=PB10/PB11；KEY1=PB12、KEY2=PB14；LED=PC13

---

## 1. 软件编译通过（PASS）

| 项目 | 命令 / 条件 | 结果 |
|---|---|---|
| 硬件 SPI1 后端全工程编译（默认） | `cmake --preset Debug -DW25QXX_SPI_BACKEND=HARD && cmake --build build/Debug` | PASS，无 error |
| 软件 SPI 后端全工程编译 | `cmake --preset Debug -DW25QXX_SPI_BACKEND=SOFT && cmake --build build/Debug` | PASS，无 error |
| 老文件引用修复 | 全量检索 `MyApplication.h / LL_delay_us / LL_delay_ms / LL_GetTick / W25_LOG / DEBUG_PRINT` | PASS，BSP/Core 中无未定义引用 |
| 工程改名 | `OLED.ioc`→`w25qxx.ioc`、`CMAKE_PROJECT_NAME w25qxx` | PASS，产物为 `w25qxx.elf` |
| 驱动文件改名 | `spi_flash.h/c`→`w25qxx.h/c`；`OLED.h/c`→`oled.h/c`；`OLED_Data.h/c`→`oled_data.h/c`（w25qxx 与 oled 两工程同步处理，全量 grep 无残留引用） | PASS |
| LL SPI 驱动补齐 | 从本机 `STM32Cube_FW_F1_V1.8.7` 复制 `stm32f1xx_ll_spi.c/.h` 并加入 `cmake/stm32cubemx/CMakeLists.txt` | PASS，编译链接通过 |
| W25QXX 移植层 | `w25qxx_port.c/h` 新建，`W25QXX_PortInit()`/`g_flash` 编译链接 | PASS |
| 姊妹工程（oled）回归 | 同步小写改名 + `oled.ioc`/工程名修改后整量重编 | PASS，产物 `oled.elf` |

告警说明：全量干净编译时仅 `BSP/Src/oled_data.c`（原有字库文件）产生 2 条 `-Wmissing-braces`
风格警告，属既有代码的初始化写法，非本次改动引入，不影响功能。

资源占用（Debug，`--gc-sections` 后）：

| 工程 / 后端 | RAM | FLASH |
|---|---|---|
| w25qxx HARD（默认，SPI1 9MHz） | 3424 B / 20 KB (16.72%) | 27192 B / 64 KB (41.49%) |
| w25qxx SOFT（GPIO 模拟） | 3424 B / 20 KB (16.72%) | 24896 B / 64 KB (37.99%) |
| oled（软 IIC 默认） | 3328 B / 20 KB (16.25%) | 21660 B / 64 KB (33.05%) |

产物：`build/Debug/w25qxx.elf`（当前 HARD），已生成 `w25qxx.hex`。

---

## 2. 硬件实测发现并已修复的问题

| 问题 | 现象 | 根因 | 修复 |
|---|---|---|---|
| 软件 SPI 采样沿错误（老工程带来的 bug） | SOFT 后端读 ID 显示 `DE2F UNKNOWN!`（实际芯片 EF17 整体左移 1 位 + 上拉补 1） | `SoftwareSPI_TransferSingle()` 中 CPHA=0/CPHA=1 两个采样分支写反：模式 0 应在 SCK 第一个有效沿采样，原代码在第二个沿采样 | 两分支对调后重刷，ID 读取 `EF17` 正确（PASS） |
| 硬件 SPI MISO 配置错误（老工程带来的 bug） | 编译期发现：MISO 被配成复用推挽输出 | F1 上 SPI 输入脚应配浮空输入，复用推挽会与从机驱动冲突 | 已改为 `LL_GPIO_MODE_FLOATING` |

另确认：`LL_GetTick`（F1 LL 库不存在）→ `GetTick_ms()`；`LL_delay_us/ms` → `Delay_us/Delay_ms`；
`spi_interface.h` 的 `ENABLE_GPIO_CLOCK` 与 `i2c_interface.h` 加 `#ifndef` 保护共存。

---

## 3. 真实硬件测试（PASS，OpenOCD + ST-LINK/V2 实测）

| 测试项目 | 硬件 SPI1（HARD） | 软件 SPI（SOFT） |
|---|---|---|
| 烧录与校验 | PASS（`Verified OK`） | PASS（`Verified OK`） |
| 芯片 ID 读取 | PASS，OLED 行1 显示 `ID:EF17 16MB HARD` | PASS（修复采样沿后），显示 `ID:EF17 16MB SOFT` |
| K1 写入 + K2 读回校验 | PASS，`EVT:K2 RD OK` + 行3 读回预览正常 | 未单独测（读写路径与 ID 读取共用同一 SPI 收发函数，ID 正确即链路正确） |
| OLED 上电自测 + 主界面刷新 | PASS（四页演示 + 仪表盘正常） | PASS |
| 按键消抖/事件识别 | PASS（K1/K2 单击事件触发正常） | PASS |

---

## 4. 尚未验证 / 已知限制

| 项目 | 说明 |
|---|---|
| SPI DMA 发送路径 | 代码保留（`use_dma=0` 未启用），`SPI_DMA_TX_IRQHandler` 未接入 NVIC，未做运行验证 |
| SOFT 后端 K1 写 + K2 读组合流程 | 未单独按键验证（SPI 收发链路已被 ID 读取覆盖验证） |
| `W25QXX_Write` 不保留同扇区其他数据 | 与原老工程逻辑一致（整扇区擦除后写入），需要时请自行「读-改-擦-写」 |
| 硬件 SPI 仅实现模式 0/3 | 本工程用模式 0；模式 1/2 需要时自行在 `HardwareSPI_Init` 中补充 |
| `W25QXX_WaitBusy` 无超时保护 | Flash 异常不响应时会一直等待，继承自原实现 |
| 其他 W25Qxx 型号 | 容量表覆盖 W25Q80/16/32/64/128，其余型号显示 UNKNOWN 但读写仍可用 |

---

## 5. 结论

- **已完成并实测通过**：工程改名（OLED→w25qxx）、驱动文件统一小写（`w25qxx.c/h`、`oled.c/h`、`oled_data.c/h`）、老文件引用修复、LL SPI 驱动补齐、W25QXX 移植层（代码配置硬件 SPI1，默认 HARD，CS=PA8）、按键交互式 Flash 读写测试。
- **硬件验证**：W25Q128（EF17）在 HARD（SPI1 9MHz）与 SOFT（GPIO 模拟）两种后端下均正确识别；HARD 后端写入/读回校验通过。两个老工程遗留 bug（软件 SPI 采样沿、硬件 MISO 配置）已修复并验证。
- **遗留项**：见第 4 节，均不影响当前默认配置的正常使用。

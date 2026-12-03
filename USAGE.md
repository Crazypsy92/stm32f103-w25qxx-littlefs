# 使用指南（STM32F103C8T6 + W25Qxx）

本工程是裸机工程：STM32F103C8T6 通过 SPI 读写 W25Qxx NOR Flash，同时在 SSD1306 OLED 上显示芯片 ID、读写结果，并用两个按键触发擦除/写入/读回测试。

## 1. 芯片与系统配置

| 项目 | 配置 |
|---|---|
| MCU | STM32F103C8T6，Cortex-M3，LQFP48 |
| 存储 | 64 KB Flash / 20 KB SRAM |
| 主频 | HSE 8 MHz → PLL ×9 = 72 MHz |
| 总线 | AHB 72 MHz / APB1 36 MHz / APB2 72 MHz |
| Flash 等待周期 | 2 WS（`LL_FLASH_LATENCY_2`） |
| 库 | STM32Cube LL（FW_F1 V1.8.7），无 HAL 外设初始化 |
| 构建 | CMake + Ninja + arm-none-eabi-gcc |
| 调试/烧录 | SWD（ST-LINK），OpenOCD |
| 供电 | 3.3 V（W25Qxx、OLED 均为 3.3 V 器件，不可接 5 V） |

**CubeMX 只配置了时钟与 3 个 GPIO**（PC13、PB12、PB14、HSE）。SPI1、I2C2 均由驱动代码自行完成时钟、引脚、外设初始化，**不需要在 CubeMX 里使能 SPI/I2C**。

## 2. 外设与引脚资源

| 功能 | 外设 | 引脚 | 配置 |
|---|---|---|---|
| W25Qxx 时钟 | SPI1_SCK | PA5 | 复用推挽，9 MHz（72 MHz ÷ 8），模式 0 |
| W25Qxx 主出从入 | SPI1_MOSI | PA7 | 复用推挽 |
| W25Qxx 主入从出 | SPI1_MISO | PA6 | 浮空输入 |
| W25Qxx 片选 | GPIO 输出 | PA8 | 推挽输出，低有效，默认拉高 |
| OLED 时钟 | PB10 | I2C2_SCL / GPIO | 默认软件 IIC；可选硬件 I2C2 400 kHz |
| OLED 数据 | PB11 | I2C2_SDA / GPIO | 同上，7 位地址 0x3C |
| 按键 1 | GPIO 输入 | PB12 | 内部上拉，按下为低 |
| 按键 2 | GPIO 输入 | PB14 | 内部上拉，按下为低 |
| 运行灯 | GPIO 输出 | PC13 | 推挽，低电平点亮 |
| 调试口 | SWD | PA13 / PA14 | 程序运行时保留 SW-DP |
| 时间基准 | SysTick + DWT | — | 1 ms 心跳 + 微秒延时 |

未使用：USART、USB、ADC、定时器、DMA、外部中断。

资源占用（Debug，`--gc-sections` 后实测，详见 `TEST_REPORT.md`）：

| 后端 | Flash | SRAM |
|---|---|---|
| HARD（SPI1，默认） | 27192 B / 64 KB（41.5%） | 3424 B / 20 KB（16.7%） |
| SOFT（GPIO 模拟） | 24896 B / 64 KB（38.0%） | 3424 B / 20 KB（16.7%） |

## 3. 接线

### 3.1 W25Qxx（重点）

以 W25Q128 模块为例（SOIC-8 或 6 针/8 针转接板）：

| W25Qxx 引脚 | 接到 | 说明 |
|---|---|---|
| VCC（8） | 3.3 V | 必须 3.3 V，模块旁就近放 0.1 µF 去耦 |
| GND（4） | GND | 与 STM32、ST-LINK 共地 |
| CS# / SS（1） | PA8 | 片选，低有效；建议 10 kΩ 上拉到 3.3 V |
| CLK / SCK（6） | PA5 | SPI1 时钟 |
| DI / IO0 / MOSI（5） | PA7 | STM32 发 → Flash 收 |
| DO / IO1 / MISO（2） | PA6 | Flash 发 → STM32 收 |
| WP# / IO2（3） | 3.3 V | 标准 SPI 模式必须为高，10 kΩ 上拉 |
| HOLD# / RESET# / IO3（7） | 3.3 V | 标准 SPI 模式必须为高，10 kΩ 上拉 |

注意事项：

- **DI/DO 不要接反**：MCU 的 MOSI(PA7) 接 Flash 的 DI，MCU 的 MISO(PA6) 接 Flash 的 DO。
- 6 针模块通常已在板上处理 WP#/HOLD#；裸芯片或 8 针模块必须把这两个脚拉高，否则写入会失败或读出异常。
- 不支持 5 V：W25Qxx 与 STM32 都是 3.3 V 逻辑，切勿把模块 VCC 接到 5 V。
- 杜邦线尽量短（建议 < 10 cm），SPI 9 MHz 下长线容易读 ID 出错。

### 3.2 OLED（SSD1306，IIC）

| OLED 引脚 | 接到 | 说明 |
|---|---|---|
| VCC | 3.3 V | 勿接 5 V（部分模块带稳压，按模块标注） |
| GND | GND | 共地 |
| SCL | PB10 | 软件 IIC 或 I2C2_SCL |
| SDA | PB11 | 软件 IIC 或 I2C2_SDA |

模块一般自带 4.7 kΩ 上拉；若为裸屏，需在 SCL/SDA 到 3.3 V 各加 4.7 kΩ。地址默认 `0x3C`，少数模块为 `0x3D`（改 `BSP/Src/oled_port.c` 的 `OLED_I2C_DEV_ADDR`）。

### 3.3 按键、LED 与调试口

| 器件 | 接线 |
|---|---|
| KEY1 | PB12 ↔ 按键 ↔ GND（内部上拉，无需外部电阻） |
| KEY2 | PB14 ↔ 按键 ↔ GND |
| LED | 板载 PC13 低电平点亮；外接时 LED 阳极经 330 Ω 接 3.3 V，阴极接 PC13 |
| ST-LINK | SWDIO→PA13，SWCLK→PA14，GND→GND，3.3 V 参考→3.3 V |
| 启动 | BOOT0 = 0（从 Flash 启动） |

## 4. 编译与烧录

```bash
# 默认：OLED 软件 IIC + W25Qxx 硬件 SPI1
cmake --preset Debug
cmake --build build/Debug

# 烧录（ST-LINK + SWD）
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
  -c "program build/Debug/LittleFS.elf verify reset exit"
```

切换后端（preset 会沿用缓存，必须显式带 `-D`）：

```bash
cmake --preset Debug -DW25QXX_SPI_BACKEND=SOFT   # 软件 SPI，约 500 kHz
cmake --preset Debug -DW25QXX_SPI_BACKEND=HARD   # 硬件 SPI1，9 MHz（默认）
cmake --preset Debug -DOLED_I2C_BACKEND=HARD     # OLED 改用硬件 I2C2
cmake --build build/Debug
```

改接线时只需修改 [w25qxx_port.c](BSP/Src/w25qxx_port.c#L17-L32) 顶部的 `W25QXX_CS/SCK/MISO/MOSI_PORT/PIN` 与 `W25QXX_SPI_*` 宏；OLED 对应 [oled_port.c](BSP/Src/oled_port.c#L16-L24)。

## 5. 上电后的使用流程

1. 上电先进行 OLED 自测（文本数字 → 汉字 → 图形 → 反显），约 4.5 秒。
2. 进入主界面：

```
RUN:0s LED:OFF         运行秒数 + LED 状态（1 秒刷新）
ID:EF17 16MB HARD      芯片 ID + 容量 + SPI 后端
EVT:NONE               最近一次操作结果
RD:------------        读回数据预览
```

3. 按键操作：

| 操作 | 功能 | 正常现象 |
|---|---|---|
| K1 单击 | 向地址 `0x0000` 写入 `"W25QXX-TEST-OK!"`（16 字节，自动擦除所在扇区） | `EVT:K1 WR DONE` |
| K2 单击 | 读回并比对 | `EVT:K2 RD OK`，`RD:W25QXX-TEST-O` |
| K1 长按 | 擦除 0 号扇区（4 KB） | `EVT:K1 ERASE SEC0` |
| K2 长按 | 重新读取芯片 ID | `EVT:K2 REREAD ID`，行 1 刷新 |

ID 对照：W25Q80=`EF13`(1 MB)、W25Q16=`EF14`(2 MB)、W25Q32=`EF15`(4 MB)、W25Q64=`EF16`(8 MB)、W25Q128=`EF17`(16 MB)。

## 6. 代码中直接使用 Flash

初始化只需一次（`main()` 中已调用，必须在 `Timebase_Init()` 之后）：

```c
#include "w25qxx_port.h"

W25QXX_PortInit();                 /* 配置 SPI + CS，读 ID 到 g_flash */
```

读写擦除：

```c
uint8_t buf[32];
W25QXX_Read(&g_flash, buf, 0x001000, sizeof(buf));
W25QXX_Write(&g_flash, buf, 0x001000, sizeof(buf));   /* 会先擦除覆盖到的扇区 */
W25QXX_EraseSector(&g_flash, 0x001000);               /* 地址可落在扇区内任意位置 */
```

返回值 `W25QXX_OK / W25QXX_ERROR_PARAM / W25QXX_ERROR_TIMEOUT`，写/擦除超时分别为 100 ms（页）、3 s（扇区）、200 s（全片）。

**重要**：`W25QXX_Write()` 会整扇区擦除后再写，同扇区其他数据会丢失。需要保留时按“读出 → 修改 → 擦除 → 回写”处理。

## 7. 常见问题

| 现象 | 排查 |
|---|---|
| 行 1 显示 `ID:0000 UNKNOWN!` 或 `FFFF` | 检查 3.3 V 供电、共地、CS=PA8、SCK/MISO/MOSI 是否接对；WP#/HOLD# 是否拉高；杜邦线是否过长 |
| ID 数值错位（如 `DE2F`） | 软件 SPI 采样沿异常；确认使用当前版本的 `spi_interface.c` |
| 能读 ID，写入/擦除失败 | 多为 WP#/HOLD# 未拉高，或 Flash 处于掉电模式未唤醒 |
| OLED 全黑 | 地址 0x3C/0x3D 不符、SCL/SDA 接反、缺上拉、未共地 |
| 改了接线不生效 | 引脚宏在 `w25qxx_port.c` / `oled_port.c` 顶部，改完需重新编译烧录 |
| 切换 SOFT/HARD 后编译没变化 | CMake 缓存沿用旧值，重新配置时必须显式带 `-DW25QXX_SPI_BACKEND=...` |
| 烧录后 SWD 连不上 | 重新用 CubeMX 生成代码会覆盖 `main.c` 中的 `LL_GPIO_AF_Remap_SWJ_NOJTAG()`，需改回该行（不能是 `DisableRemap_SWJ`） |
| 软件 SPI 速度只有约 500 kHz | 正常，半周期 1 µs；要提速可减小 `W25QXX_SW_DELAY_US`，但需保证时序稳定 |

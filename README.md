# STM32F103C8T6 + W25QXX + LittleFS + EC11 旋转菜单工程

基于 **STM32CubeMX (LL 库) + CMake + Ninja + arm-none-eabi-gcc** 的裸机工程，在 **STM32F103C8T6** 上运行 **LittleFS** 文件系统（后端为 **W25Qxx SPI NOR Flash**），并通过 **SSD1306 OLED + free_menu 多级菜单 + EC11 硬件正交编码器** 进行交互测试。

---

## 一、目录结构

```text
LittleFS/
├── BSP/
│   ├── Inc/ & Src/
│   │   ├── delay.*          SysTick 1ms 时基 + DWT 微秒延时
│   │   ├── i2c_interface.*  软件 / 硬件 I2C2 接口抽象
│   │   ├── oled_port.*      SSD1306 移植层
│   │   ├── oled.* / oled_data.*  OLED 驱动与字库
│   │   ├── spi_bus.h        MCU 无关抽象 SPI 总线接口
│   │   ├── spi_stm32_ll.*   STM32F1 LL 库 SPI 实现（支持 SPI1/SPI2）
│   │   ├── bsp_spi.*        板级共享 SPI2 总线管理
│   │   ├── w25qxx.*         W25Qxx 纯协议层驱动
│   │   ├── w25qxx_port.*    W25Qxx 板级移植层（CS=PA8 + 绑定 SPI2）
│   │   ├── ec11_port.*      EC11 旋转编码器（TIM3 4倍频硬件正交解码）
│   │   ├── multi_button.*   MultiButton 裸机按键状态机
│   │   ├── key_port.*       按键硬件适配层（KEY1 + EC11 按键）
│   │   ├── menu_hal.*       菜单显示抽象层 + SSD1306 差分刷新适配器
│   │   ├── free_menu.*      声明式多级菜单引擎
│   │   └── app_test.*       LittleFS + 菜单交互演示应用
├── LittleFS/
│   ├── lfs.c / lfs.h        LittleFS 核心源码
│   ├── lfs_util.c / .h      LittleFS 工具宏与 CRC/内存封装
│   └── lfs_port.c / .h      LittleFS 移植层（对接 W25QXX_Device）
├── Core/                    CubeMX 生成的系统初始化与中断代码
├── Drivers/                 CMSIS 与 STM32F1xx LL 驱动
├── cmake/                   GCC / Clang 工具链与 CubeMX CMake 配置
├── CMakeLists.txt           顶层构建脚本（工程名 LittleFS）
├── CMakePresets.json        Debug / Release 构建预设
└── LittleFS.ioc             STM32CubeMX 工程文件
```

---

## 二、硬件接线

| 外设 | 信号 | STM32F103C8T6 引脚 | 说明 |
| :--- | :--- | :--- | :--- |
| **W25QXX Flash** | `SCK` | `PB13` (`SPI2_SCK`) | APB1 36MHz，分频至 9MHz |
| | `MISO` | `PB14` (`SPI2_MISO`) | 避开 `PA6/PA7`，不与 TIM3 冲突 |
| | `MOSI` | `PB15` (`SPI2_MOSI`) | — |
| | `CS` | `PA8` | 软件控制片选 |
| **EC11 编码器** | `A 相` | `PA6` (`TIM3_CH1`) | 上拉输入，4 倍频硬件正交解码 |
| | `B 相` | `PA7` (`TIM3_CH2`) | 上拉输入 + 硬件数字滤波 |
| | `KEY` | `PB0` | 上拉输入（单击确认，长按返回） |
| **OLED (SSD1306)** | `SCL` | `PB10` | 默认软件 I2C（可通过 CMake 切 `HARD` I2C2） |
| | `SDA` | `PB11` | — |
| **板载按键 / LED** | `KEY1` | `PB12` | 上拉输入（可辅助作为确认键） |
| | `LED` | `PC13` | 低电平点亮 |
| **SWD 调试** | `SWDIO / SWCLK` | `PA13 / PA14` | 已启用 `NOJTAG` 保留 SWD |

> 注意：`PB14` 已分配给 `SPI2_MISO`，因此 `key_port.c` 中屏蔽了原 `KEY2 (PB14)` 轮询，防止读写 Flash 时误触发按键；返回上一级请使用 **EC11 长按**。

---

## 三、LittleFS 移植说明

本工程将 LittleFS 移植到裸机 STM32F103C8T6 + W25Qxx 上，主要适配点如下：

### 1. 块设备接口对接（`LittleFS/lfs_port.c`）
LittleFS 通过 `struct lfs_config` 的四个回调访问底层存储：
- `W25QXX_lfs_read`：调用 `W25QXX_Read(&g_flash, buffer, addr, size)`
- `W25QXX_lfs_prog`：调用 `W25QXX_Write_NoCheck(&g_flash, buffer, addr, size)`（由 LittleFS 保证先擦后写，直接页写即可）
- `W25QXX_lfs_erase`：调用 `W25QXX_EraseSector(&g_flash, addr)`（4KB 扇区擦除）
- `W25QXX_lfs_sync`：直接返回 `LFS_ERR_OK`（`W25QXX` 写入内部已等待 BUSY 清零）

### 2. 参数与静态缓存配置
为适应 STM32F103C8T6（20KB RAM / 64KB Flash）裸机环境，关闭动态内存分配并采用静态缓存：
- 在 [CMakeLists.txt](CMakeLists.txt) 中定义：`LFS_NO_MALLOC`、`LFS_NO_DEBUG`、`LFS_NO_WARN`、`LFS_NO_ERROR`。
- `cfg_W25QXX` 参数：
  - `read_size = 128`、`prog_size = 256`、`cache_size = 256`、`lookahead_size = 16`、`block_cycles = 100`
  - `block_size = 4096`（与 W25Qxx 4KB 扇区一致）
  - `block_count`：在 `LFS_Init()` 中根据 `g_flash.capacity / 4096` 动态计算（未识别到容量时回退到 `FLASH_MODEL` 默认值）。
- 文件打开统一使用 `lfs_file_opencfg(..., &file_cfg)` 搭配静态 `file_buf[256]`，避免堆内存碎片。

### 3. Flash 体积优化
在 `Debug`（`-O0`）模式下直接编译 `lfs.c` 会超过 64KB Flash，因此在 [CMakeLists.txt](CMakeLists.txt) 中单独对 `LittleFS/lfs.c` 和 `LittleFS/lfs_util.c` 设置 `-Os` 编译选项，保证全部调试符号保留的同时将 Flash 占用控制在约 54KB（~83%）。

### 4. 提供的业务接口（`LittleFS/lfs_port.h`）
- `LFS_Init()` / `LFS_DeInit()` / `LFS_Format()` / `LFS_IsMounted()`
- `LFS_GetUsedBlocks()` / `LFS_GetTotalBlocks()`
- `LFS_SelfTest()` / `LFS_WriteFile()` / `LFS_ReadFile()` / `LFS_Delete()` / `LFS_ListDir()`

---

## 四、菜单交互说明

上电后自动挂载 LittleFS 并进入 `LittleFS Menu`：
- **旋转 EC11**：上下滚动菜单项 / 调节参数
- **EC11 单击（或 KEY1 单击）**：进入子菜单 / 执行动作 / 确认
- **EC11 长按**：返回上一级菜单 / 退出编辑

菜单结构：
- `LittleFS`：`Status`、`Used Blk`、`Self Test`、`Write Demo`、`Read Demo`、`Delete Demo`、`Mount/Init`、`Format FS`（执行动作后会弹出结果提示框）
- `Flash Info`：`ID`、`Size`、`Total Blk`、`Refresh ID`
- `System`：`Uptime`、`LED` 开关、`EC11 Pos`（按下清零）

---

## 五、编译与烧录

```bash
# 配置并编译 Debug 版本（默认软件 I2C）
cmake --preset Debug
cmake --build --preset Debug

# 如需切换 OLED 为硬件 I2C2：
# cmake --preset Debug -DOLED_I2C_BACKEND=HARD && cmake --build --preset Debug

# 编译 Release 版本
cmake --preset Release
cmake --build --preset Release

# 烧录（ST-Link + OpenOCD）
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
  -c "program build/Debug/LittleFS.elf verify reset exit"
```

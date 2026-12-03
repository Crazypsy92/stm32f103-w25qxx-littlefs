/**
 * @file bsp_includes.h
 * @brief BSP 总头文件（原 MyApplication.h）
 * @details 裸机版统一头文件入口：包含系统基础头文件、标准库头文件及全部 BSP 模块头文件。
 *          已移除 FreeRTOS 相关头文件，工程不再依赖任何 RTOS。
 * @author 西伯利亚小菜狗
 * @version 2.0 (bare-metal)
 */
#ifndef __BSP_INCLUDES_H__
#define __BSP_INCLUDES_H__

/* Includes ------------------------------------------------------------------*/
#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>

/* BSP 模块 */
#include "delay.h"          /* 统一时间基准 Timebase */
#include "multi_button.h"   /* MultiButton 状态机（裸机） */
#include "key_port.h"       /* 按键硬件适配层 */
#include "i2c_interface.h"  /* 软件 / 硬件 IIC 接口 */
#include "oled_port.h"      /* OLED 移植层（引脚/地址配置 + 底层收发） */
#include "oled.h"           /* OLED 设备驱动 */
#include "spi_bus.h"        /* SPI 总线抽象接口（MCU 无关） */
#include "bsp_spi.h"        /* 板级 SPI1 总线（设备共享） */
#include "w25qxx.h"         /* W25Qxx 设备驱动 */
#include "w25qxx_port.h"    /* W25QXX 移植层（板级引脚/SPI 配置） */
#include "ec11_port.h"      /* EC11 旋转编码器适配层 */
#include "menu_hal.h"       /* 菜单显示抽象层 */
#include "free_menu.h"      /* 轻量级多级菜单引擎 */
#include "lfs_port.h"       /* LittleFS 移植层 */
#include "app_test.h"       /* 应用层测试模块 */

#ifndef DEBUG
#define DEBUG 0
#endif
#if DEBUG
#define DEBUG_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
#define DEBUG_PRINTF(fmt, ...) do {} while (0)
#endif

#ifndef App_Printf
#define App_Printf(...) printf(__VA_ARGS__)
#endif

#endif /* __BSP_INCLUDES_H__ */

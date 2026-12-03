/**
 * @file    bsp_spi.h
 * @brief   板级 SPI 总线接口（与 MCU 无关）
 * @details 同一物理 SPI 外设只在这里创建一次，多个设备通过
 *          BSP_SPI_GetBus() 取得同一个 spi_bus_t 共享使用。
 */
#ifndef __BSP_SPI_H__
#define __BSP_SPI_H__

#include "spi_bus.h"

/**
 * @brief 获取板级共享 SPI 抽象总线（当前配置为 SPI2，首次调用时自动完成 GPIO/外设初始化）
 * @note  各设备共享该总线，各自在传输前切换速率/模式
 */
spi_bus_t *BSP_SPI_GetBus(void);

#endif /* __BSP_SPI_H__ */

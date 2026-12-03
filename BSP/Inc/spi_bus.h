/**
 * @file    spi_bus.h
 * @brief   SPI 总线抽象接口（MCU 无关）
 * @details 纯接口层：不包含任何 MCU / LL / HAL 头文件。
 *          驱动与移植层只依赖本文件；具体实现（如 spi_stm32_ll.c）负责
 *          产生真实 SPI 时序。换 MCU 时替换实现文件即可。
 *
 *          总线按"物理外设"建模：同一 SPI 外设上的多个设备共享一个 spi_bus_t，
 *          每次传输前通过 spi_bus_configure() 切换到该设备需要的速率/模式。
 */
#ifndef __SPI_BUS_H__
#define __SPI_BUS_H__

#include <stdint.h>
#include <stddef.h>

/** @brief SPI 时钟模式（极性与相位） */
typedef enum {
    SPI_BUS_MODE_0 = 0,   /* CPOL=0, CPHA=0 */
    SPI_BUS_MODE_1,       /* CPOL=0, CPHA=1 */
    SPI_BUS_MODE_2,       /* CPOL=1, CPHA=0 */
    SPI_BUS_MODE_3        /* CPOL=1, CPHA=1 */
} spi_bus_mode_t;

/** @brief 设备级总线参数 */
typedef struct {
    uint32_t       clock_hz;   /* 目标 SCLK 频率（Hz），实现方可向下取整到可达分频 */
    spi_bus_mode_t mode;       /* 时钟模式 */
} spi_bus_config_t;

/** @brief 总线对象（不透明） */
typedef struct spi_bus spi_bus_t;

/** @brief 总线操作表：由具体实现填充 */
typedef struct {
    /**
     * @brief 切换总线参数
     * @return 0 成功，负值失败
     * @note  实现方应缓存当前参数，参数未变化时直接返回，避免重复配置外设
     */
    int (*configure)(spi_bus_t *bus, const spi_bus_config_t *cfg);

    /**
     * @brief 全双工传输 len 字节
     * @param tx  发送缓冲区，不能为 NULL
     * @param rx  接收缓冲区，可为 NULL（只发不收）
     * @return 0 成功，负值失败（超时等）
     * @note  片选由设备层管理，本函数不操作 CS
     */
    int (*transfer)(spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, uint32_t len);
} spi_bus_ops_t;

struct spi_bus {
    const spi_bus_ops_t *ops;   /* 操作表 */
    void                *ctx;   /* 实现方私有上下文 */
};

/** @brief 切换总线参数（空指针安全） */
static inline int spi_bus_configure(spi_bus_t *bus, const spi_bus_config_t *cfg)
{
    if (bus == NULL || bus->ops == NULL || bus->ops->configure == NULL || cfg == NULL) {
        return -1;
    }
    return bus->ops->configure(bus, cfg);
}

/** @brief 总线传输（空指针安全） */
static inline int spi_bus_transfer(spi_bus_t *bus, const uint8_t *tx, uint8_t *rx, uint32_t len)
{
    if (bus == NULL || bus->ops == NULL || bus->ops->transfer == NULL || tx == NULL || len == 0U) {
        return -1;
    }
    return bus->ops->transfer(bus, tx, rx, len);
}

#endif /* __SPI_BUS_H__ */

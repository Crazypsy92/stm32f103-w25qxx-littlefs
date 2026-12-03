/**
 * @file    bsp_spi.c
 * @brief   板级 SPI2 总线实现（STM32F1）
 * @details 全工程唯一的 SPI2 引脚/外设配置点。
 *          设备不再各自初始化 SPI，避免后初始化者覆盖前者的速率/模式。
 */
#include "bsp_spi.h"
#include "spi_stm32_ll.h"
#include "main.h"

/* ================================================================================== */
/* 板级配置（按实际硬件修改）                                         */
/* ================================================================================== */

#define BSP_SPI_PERIPH      SPI2
#define BSP_SPI_PCLK_HZ     36000000U   /* APB1 = 36MHz */

#define BSP_SPI_SCK_PORT    GPIOB
#define BSP_SPI_SCK_PIN     LL_GPIO_PIN_13
#define BSP_SPI_MISO_PORT   GPIOB
#define BSP_SPI_MISO_PIN    LL_GPIO_PIN_14
#define BSP_SPI_MOSI_PORT   GPIOB
#define BSP_SPI_MOSI_PIN    LL_GPIO_PIN_15

/* ================================================================================== */
/* 内部变量                                                           */
/* ================================================================================== */

static const spi_stm32_ll_hw_t s_spi_hw = {
    .periph    = BSP_SPI_PERIPH,
    .pclk_hz   = BSP_SPI_PCLK_HZ,
    .sck_port  = BSP_SPI_SCK_PORT,
    .sck_pin   = BSP_SPI_SCK_PIN,
    .miso_port = BSP_SPI_MISO_PORT,
    .miso_pin  = BSP_SPI_MISO_PIN,
    .mosi_port = BSP_SPI_MOSI_PORT,
    .mosi_pin  = BSP_SPI_MOSI_PIN,
};

static spi_stm32_ll_t s_spi;
static uint8_t s_spi_inited = 0U;

/* ================================================================================== */
/* 对外接口                                                           */
/* ================================================================================== */

spi_bus_t *BSP_SPI_GetBus(void)
{
    if (!s_spi_inited) {
        spi_stm32_ll_init(&s_spi, &s_spi_hw);
        s_spi_inited = 1U;
    }
    return spi_stm32_ll_bus(&s_spi);
}

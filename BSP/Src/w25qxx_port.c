/**
 * @file    w25qxx_port.c
 * @brief   W25QXX 移植层（STM32F1 + LL 库）
 * @details 唯一与 MCU 相关的文件：负责片选引脚初始化，并把共享 SPI2 总线
 *          以 W25QXX_Bus 回调表的形式交给驱动。
 *          SPI 外设本身由 bsp_spi.c 统一管理。
 */
#include "w25qxx_port.h"
#include "bsp_spi.h"
#include "main.h"
#include "delay.h"

/* ================================================================================== */
/* 板级配置（按实际硬件修改）                                         */
/* ================================================================================== */

/* W25QXX 接线：CS=PA8  SCK=PB13  MISO=PB14  MOSI=PB15（SPI2 默认引脚，CS 用 PA8，避开 TIM3 PA6/PA7） */
#define W25QXX_CS_PORT      GPIOA
#define W25QXX_CS_PIN       LL_GPIO_PIN_8

/* 设备级总线参数：9MHz（72MHz/8），模式 0（W25Qxx 支持模式 0/3） */
#define W25QXX_SPI_CLOCK_HZ 9000000U
#define W25QXX_SPI_MODE     SPI_BUS_MODE_0

/* ================================================================================== */
/* 内部变量                                                           */
/* ================================================================================== */

/** @brief 总线回调的上下文：共享总线 + 本设备参数 + 片选引脚 */
typedef struct {
    spi_bus_t        *bus;
    spi_bus_config_t  cfg;
    GPIO_TypeDef     *cs_port;
    uint32_t          cs_pin;
} W25QXX_PortCtx;

static W25QXX_PortCtx s_ctx = {
    .bus     = NULL,
    .cfg     = { W25QXX_SPI_CLOCK_HZ, W25QXX_SPI_MODE },
    .cs_port = W25QXX_CS_PORT,
    .cs_pin  = W25QXX_CS_PIN,
};

/* ================================================================================== */
/* 总线回调实现（驱动通过这些函数访问硬件）                            */
/* ================================================================================== */

static void W25QXX_Port_CS_Low(void *ctx)
{
    W25QXX_PortCtx *p = (W25QXX_PortCtx *)ctx;

    /* 每次片选有效前切到本设备参数；参数未变时实现内部直接返回 */
    (void)spi_bus_configure(p->bus, &p->cfg);
    LL_GPIO_ResetOutputPin(p->cs_port, p->cs_pin);
}

static void W25QXX_Port_CS_High(void *ctx)
{
    W25QXX_PortCtx *p = (W25QXX_PortCtx *)ctx;
    LL_GPIO_SetOutputPin(p->cs_port, p->cs_pin);
}

static uint8_t W25QXX_Port_Swap(void *ctx, uint8_t tx)
{
    W25QXX_PortCtx *p = (W25QXX_PortCtx *)ctx;
    uint8_t rx = 0xFFU;

    (void)spi_bus_transfer(p->bus, &tx, &rx, 1U);
    return rx;
}

static uint32_t W25QXX_Port_Millis(void *ctx)
{
    (void)ctx;
    return GetTick_ms();
}

/* 交给驱动的抽象总线（生命周期覆盖整个运行期） */
static const W25QXX_Bus s_w25qxx_bus = {
    W25QXX_Port_CS_Low,
    W25QXX_Port_CS_High,
    W25QXX_Port_Swap,
    W25QXX_Port_Millis,
    &s_ctx
};

/* ================================================================================== */
/* 片选引脚初始化                                                     */
/* ================================================================================== */

static void W25QXX_CS_Init(void)
{
    LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_GPIOA);

    GPIO_InitStruct.Pin        = W25QXX_CS_PIN;
    GPIO_InitStruct.Mode       = LL_GPIO_MODE_OUTPUT;
    GPIO_InitStruct.Speed      = LL_GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    LL_GPIO_Init(W25QXX_CS_PORT, &GPIO_InitStruct);

    /* 默认不选中 */
    LL_GPIO_SetOutputPin(W25QXX_CS_PORT, W25QXX_CS_PIN);
}

/* ================================================================================== */
/* 移植接口实现                                                       */
/* ================================================================================== */

W25QXX_Device g_flash;

void W25QXX_PortInit(void)
{
    /* 1. 取得共享的 SPI 总线（首次调用时完成 GPIO/外设初始化） */
    s_ctx.bus = BSP_SPI_GetBus();

    /* 2. 片选引脚 */
    W25QXX_CS_Init();

    /* 3. 绑定总线并读 ID */
    (void)W25QXX_Init(&g_flash, &s_w25qxx_bus);
}

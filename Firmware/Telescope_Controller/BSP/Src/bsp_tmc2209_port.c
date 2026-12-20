/**
 ******************************************************************************
 * @file    bsp_tmc2209_port.c
 * @brief   TMC2209 bus for the STM32F767 Nucleo: UART5, single wire
 * @author  Christopher Saji
 * @date    2026-11-14
 ******************************************************************************
 *
 * Public functions are documented in bsp_tmc2209_port.h. This file is the
 * STM32 version; another board replaces this file, not the header.
 *
 * Hardware: UART5 in single-wire half-duplex mode (HDSEL) at 115200 baud.
 * PB9 (UART5_TX) is the only pin, wired to both drivers' PDN_UART. In this
 * mode the TX pin is released whenever nothing is being sent, so it is
 * open-drain and needs an external pull-up (RM0410 section 34.5.12).
 *
 * Transmit and receive are interrupt-driven, without DMA. The callbacks
 * are registered on huart5 with HAL_UART_RegisterCallback(), so no other module
 * has to share HAL_UART_RxCpltCallback() or HAL_UART_ErrorCallback(). Register
 * them after MX_UART5_Init(): HAL_HalfDuplex_Init() resets them to the HAL
 * defaults, and the HAL accepts them only once the UART is ready.
 */

#include "bsp_tmc2209_port.h"
#include "stm32f7xx_hal.h"

extern UART_HandleTypeDef huart5;               /* UART5 is used for serial communication with the TMC2209 */

/* Function Prototypes */
static tmc2209_status_t bsp_tmc2209_port_read(void *ctx, const uint8_t *request,
                                              size_t request_len, uint8_t *reply, size_t reply_len, uint32_t timeout_ms);

static tmc2209_status_t bsp_tmc2209_port_write(void *ctx, const uint8_t *frame, size_t frame_len, uint32_t timeout_ms);

typedef struct
{
    UART_HandleTypeDef *uart_handle;
    volatile bool transmit_done;
    volatile bool receive_done;
    volatile uint32_t error_code;
} bsp_tmc2209_port_ctx_t;

static bsp_tmc2209_port_ctx_t port_ctx;

static const tmc2209_bus_t tmc2209_bus = 
{
    .read = bsp_tmc2209_port_read,
    .write = bsp_tmc2209_port_write,
    .ctx = &port_ctx
};

/*
 * Transmit-complete callback, registered on huart5 by
 * bsp_tmc2209_port_init(). Runs in the UART 5 interrupt once
 * every byte has been transferred.
 */
static void bsp_tmc2209_port_tx_complete_callback(UART_HandleTypeDef *huart)
{
    UNUSED(huart);
    port_ctx.transmit_done = true;
}

/*
 * Receive-complete callback, registered on huart5 by
 * bsp_tmc2209_port_init(). Runs in the UART5 interrupt once every byte the
 * transfer asked for has arrived, and tells the waiting transfer to stop.
 */
static void bsp_tmc2209_port_rx_complete_callback(UART_HandleTypeDef *huart)
{
    UNUSED(huart);
    port_ctx.receive_done = true;
}

/*
 * Error callback, registered on huart5 by bsp_tmc2209_port_init(). Runs in
 * the UART5 interrupt on an overrun, framing, noise or parity error.
 *
 * Copies the error code first: for framing, noise and parity errors the HAL
 * clears huart->ErrorCode as soon as this returns. The code is stored before
 * the flag is set, so it's ready when the transfer sees the flag. Setting the
 * flag matters because after an overrun the HAL stops receiving and never
 * calls the receive-complete callback, so the transfer would otherwise wait
 * out its whole timeout.
 */
static void bsp_tmc2209_port_error_callback(UART_HandleTypeDef *huart)
{
    port_ctx.error_code = huart->ErrorCode;
    port_ctx.receive_done = true;
}

tmc2209_status_t bsp_tmc2209_port_init(void)
{
    if (huart5.gState != HAL_UART_STATE_READY)
    {
        return TMC2209_ERR_BUS;
    }

    if (HAL_UART_RegisterCallback(&huart5, HAL_UART_TX_COMPLETE_CB_ID,
                                  bsp_tmc2209_port_tx_complete_callback) != HAL_OK ||
        HAL_UART_RegisterCallback(&huart5, HAL_UART_RX_COMPLETE_CB_ID,
                                  bsp_tmc2209_port_rx_complete_callback) != HAL_OK ||
        HAL_UART_RegisterCallback(&huart5, HAL_UART_ERROR_CB_ID,
                                  bsp_tmc2209_port_error_callback) != HAL_OK)
    {
        return TMC2209_ERR_BUS;
    }

    port_ctx.uart_handle = &huart5;

    return TMC2209_OK;
}

const tmc2209_bus_t * bsp_tmc2209_port_get_bus(void)
{
    return &tmc2209_bus;
}

static tmc2209_status_t bsp_tmc2209_port_read(void *ctx, const uint8_t *request,
                                              size_t request_len, uint8_t *reply, size_t reply_len, uint32_t timeout_ms)
{
    bsp_tmc2209_port_ctx_t *tmc2209_ctx = (bsp_tmc2209_port_ctx_t *)ctx;

    if (tmc2209_ctx->uart_handle == NULL)
    {
        return TMC2209_ERR_BUS;
    }

    tmc2209_ctx->transmit_done = false;
    tmc2209_ctx->receive_done = false;
    tmc2209_ctx->error_code = HAL_UART_ERROR_NONE;

    HAL_HalfDuplex_EnableTransmitter(tmc2209_ctx->uart_handle);
    if (HAL_UART_Transmit_IT(tmc2209_ctx->uart_handle, request,
                            (uint16_t)request_len) != HAL_OK)
    {
        return TMC2209_ERR_BUS;
    }

    /* This waiting loop will be optimized once FreeRTOS is integrated */
    uint32_t start = HAL_GetTick();
    while (!tmc2209_ctx->transmit_done)
    {
        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            HAL_UART_AbortTransmit(tmc2209_ctx->uart_handle);
            return TMC2209_ERR_TIMEOUT;
        }
    }

    /* Call _AbortReceive to empty receive register */
    HAL_UART_AbortReceive(tmc2209_ctx->uart_handle);
    HAL_HalfDuplex_EnableReceiver(tmc2209_ctx->uart_handle);
    if(HAL_UART_Receive_IT(tmc2209_ctx->uart_handle, reply, 
                           (uint16_t)reply_len) != HAL_OK)
    {
        return TMC2209_ERR_BUS;
    }

    /* This waiting loop will be optimized once FreeRTOS is integrated */
    start = HAL_GetTick();
    while (!tmc2209_ctx->receive_done)
    {
        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            HAL_UART_AbortReceive(tmc2209_ctx->uart_handle);
            return TMC2209_ERR_TIMEOUT;
        }
    }

    if (tmc2209_ctx->error_code != HAL_UART_ERROR_NONE)
    {
        HAL_UART_AbortReceive(tmc2209_ctx->uart_handle);
        return TMC2209_ERR_BUS;
    }

    return TMC2209_OK;
}

static tmc2209_status_t bsp_tmc2209_port_write(void *ctx, const uint8_t *frame, size_t frame_len, uint32_t timeout_ms)
{
    bsp_tmc2209_port_ctx_t *tmc2209_ctx = (bsp_tmc2209_port_ctx_t *)ctx;

    if (tmc2209_ctx->uart_handle == NULL)
    {
        return TMC2209_ERR_BUS;
    }

    tmc2209_ctx->transmit_done = false;
    tmc2209_ctx->error_code = HAL_UART_ERROR_NONE;

    HAL_HalfDuplex_EnableTransmitter(tmc2209_ctx->uart_handle);
    if (HAL_UART_Transmit_IT(tmc2209_ctx->uart_handle, frame,
                            (uint16_t)frame_len) != HAL_OK)
    {
        return TMC2209_ERR_BUS;
    }

    /* This waiting loop will be optimized once FreeRTOS is integrated */
    uint32_t start = HAL_GetTick();
    while (!tmc2209_ctx->transmit_done)
    {
        if ((HAL_GetTick() - start) >= timeout_ms)
        {
            HAL_UART_AbortTransmit(tmc2209_ctx->uart_handle);
            return TMC2209_ERR_TIMEOUT;
        }
    }

    return TMC2209_OK;
}






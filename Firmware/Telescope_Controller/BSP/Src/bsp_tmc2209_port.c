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
 * Receive is interrupt-driven, without DMA. Transmit is polled. The callbacks
 * are registered on huart5 with HAL_UART_RegisterCallback(), so no other module
 * has to share HAL_UART_RxCpltCallback() or HAL_UART_ErrorCallback(). Register
 * them after MX_UART5_Init(): HAL_HalfDuplex_Init() resets them to the HAL
 * defaults, and the HAL accepts them only once the UART is ready.
 */

#include "bsp_tmc2209_port.h"
#include "stm32f7xx_hal.h"

#define BSP_TMC2209_MAX_TRANSFER_LEN    12U     /* Read request's 4-byte echo plus the 8-byte reply */

extern UART_HandleTypeDef huart5;               /* UART5 is used for serial communication with the TMC2209 */

typedef struct
{
    UART_HandleTypeDef *uart_handle;
    uint8_t receive_buf[BSP_TMC2209_MAX_TRANSFER_LEN];
    volatile bool receive_done;
    volatile uint32_t error_code;
} bsp_tmc2209_port_ctx_t;

static bsp_tmc2209_port_ctx_t port_ctx;

// static const tmc2209_bus_t tmc2209_bus = 
// {
//     .
// }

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
    return TMC2209_OK;
}







/**
 ******************************************************************************
 * @file    tmc2209.h
 * @brief   TMC2209 driver: register access and diagnostics over UART
 ******************************************************************************
 *
 * Reads and writes the TMC2209's registers over its single-wire UART, so the
 * application can set motor current and microstepping and check for faults.
 *
 * Hardware independent: this driver includes no HAL or RTOS headers. The
 * caller supplies the UART through tmc2209_bus_t, so the same code runs on
 * the STM32 and in PC unit tests.
 *
 * Not in scope: STEP and DIR pulses and the ENN pin. The step timers and
 * GPIO code own those.
 *
 * Reference: TMC2209 Datasheet Rev 1.09, section 4 (UART Single Wire
 * Interface) and section 5 (Register Map).
 */

#ifndef TMC2209_H
#define TMC2209_H

#include <stdint.h>
#include <stddef.h>
#include "tmc2209_regs.h"

/* --- Return Status Values --- */
typedef enum
{
    TMC2209_OK = 0,
    TMC2209_ERR_PARAM,
    TMC2209_ERR_TIMEOUT,
    TMC2209_ERR_BUS,
    TMC2209_ERR_CHECKSUM,
    TMC2209_ERR_REPLY
} tmc2209_status_t;

/* --- Bus interface ---
 *
 * The driver never touches a UART. It builds every datagram (sync, node,
 * register, data, CRC) and checks every reply; the caller supplies these two
 * functions to move the bytes.
 * 
 * These rules must be followed:
 *
 *  - read:  send the request, then fill reply with exactly reply_len bytes of
 *           the chip's answer. The single-wire echo of the request must
 *           already be removed. One call is one complete transaction.
 *  - write: send the frame, and return only after its echo has been received
 *           and discarded, so the echo can't corrupt the next read. The chip
 *           never answers a write.
 *  - Return only TMC2209_OK, TMC2209_ERR_TIMEOUT (too few bytes arrived
 *    within timeout_ms) or TMC2209_ERR_BUS (a UART error such as overrun or
 *    framing). Judging the reply's contents (TMC2209_ERR_CHECKSUM,
 *    TMC2209_ERR_REPLY) is the driver's job.
 *  - ctx belongs to the implementation. The driver passes it to every call
 *    unchanged and never looks inside.
 *
 * Both motors share one bus, so the bus must outlive every handle that points
 * at it. If two tasks can use it, each call must hold the bus for the whole
 * transaction.
 */
typedef struct
{
    tmc2209_status_t (*read)(void *ctx, const uint8_t *request, size_t request_len,
                            uint8_t *reply, size_t reply_len,
                            uint32_t timeout_ms);

    tmc2209_status_t (*write)(void *ctx, const uint8_t *frame, size_t frame_len,
                             uint32_t timeout_ms);

    void *ctx;  /* Port-private: UART_handle, flags, mutex */
} tmc2209_bus_t;

typedef struct
{
    const tmc2209_bus_t *bus;
    uint8_t node_address;
} tmc2209_t;




















#endif /* TMC2209_H */


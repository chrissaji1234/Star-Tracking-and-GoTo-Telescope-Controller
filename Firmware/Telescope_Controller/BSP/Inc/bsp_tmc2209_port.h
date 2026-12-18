/**
 ******************************************************************************
 * @file    bsp_tmc2209_port.h
 * @brief   Board bus for the TMC2209 driver
 ******************************************************************************
 *
 * Gives the TMC2209 driver the UART it talks through, as a tmc2209_bus_t.
 * This header is the same on every board. Each board supplies its own
 * bsp_tmc2209_port.c, which decides which UART to use and how the bytes
 * move (polled, interrupt or DMA).
 *
 * The port moves bytes and nothing more. It sends a frame, collects the
 * reply, and removes any single-wire echo, following the rules on
 * tmc2209_bus_t. Building datagrams and checking replies is the driver's
 * job.
 *
 * Both TMC2209s share one bus; the driver picks the chip by node address.
 */

#ifndef BSP_TMC2209_PORT_H
#define BSP_TMC2209_PORT_H

#include "tmc2209.h"

/**
 * @brief  Set up the TMC2209 bus.
 *
 * Call it once at startup, after the UART it uses has been initialised and
 * before the bus is passed to tmc2209_init(). Sends nothing to the chip.
 *
 * @retval TMC2209_OK       The bus is ready.
 * @retval TMC2209_ERR_BUS  The UART couldn't be set up, for example because
 *                          it hasn't been initialised yet.
 */
tmc2209_status_t bsp_tmc2209_port_init(void);

/**
 * @brief  Get the bus to pass to tmc2209_init().
 *
 * Both motor handles take the same bus. The port owns it, so it outlives
 * every handle. Transfers on it fail until the setup above has returned
 * TMC2209_OK.
 *
 * @return The bus. Never NULL.
 */
const tmc2209_bus_t * bsp_tmc2209_port_get_bus(void);

#endif /* BSP_TMC2209_PORT_H */
/**
 ******************************************************************************
 * @file    tmc2209.c
 * @brief   TMC2209 driver: builds request datagrams and checks replies
 * @author  Christopher Saji
 * @date    2026-11-04
 ******************************************************************************
 *
 * Public functions are documented in tmc2209.h.
 */

#include "tmc2209.h"
#include "tmc2209_regs.h"
#include <stdint.h>

/* Datagram layout: datasheet section 4.1 */
#define TMC2209_SYNC                0x05U
#define TMC2209_MASTER_ADDR         0xFFU               /* Address in every read reply */
#define TMC2209_READ_REQ_LEN        4U                  /* Sync, node, register, CRC */
#define TMC2209_READ_REPLY_LEN      8U                  /* Sync, 0xFF, register, data x4, CRC */
#define TMC2209_WRITE_REQ_LEN       8U                  /* Sync, node, register, data x4, CRC */
#define TMC2209_WRITE_BIT           0x80U /* Bit 7 is set in register address for write */

#define TMC2209_TIMEOUT_MS          20U
#define TMC2209_NODE_ADDR_MAX       3U
#define TMC2209_REG_ADDR_MAX        0x7FU   /* Bit 7 is the write flag */

/*
 * CRC-8 used by the chip: polynomial 0x07, seed 0, each byte fed
 * in bit 0 first. Same result as the function in datasheet section 4.2.
 */
static uint8_t tmc2209_crc(const uint8_t *data, uint8_t length)
{
    uint8_t crc = 0U;

    for (uint8_t i = 0U; i < length; i++)
    {
        uint8_t current_byte = data[i];

        for (uint8_t j = 0U; j < 8U; j++)
        {
            if ((crc >> 7) ^ (current_byte & 0x01U))
            {
                crc = (uint8_t)((uint8_t)(crc << 1) ^ 0x07U);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
            current_byte = current_byte >> 1;
        }
    }
    return crc;
}

/*
 * Builds one write frame and sends it. Doesn't check that the chip
 * accepted it; tmc2209_write_reg() does that with IFCNT. 
 */
static tmc2209_status_t tmc2209_send_write_frame(const tmc2209_handle_t *handle, uint8_t reg_addr, uint32_t data)
{
    uint8_t request[TMC2209_WRITE_REQ_LEN];
    tmc2209_status_t status;

    if ((handle == NULL) ||
        (reg_addr > TMC2209_REG_ADDR_MAX))
    {
        return TMC2209_ERR_PARAM;
    }

    /* Highest byte sent first for data */
    request[0] = TMC2209_SYNC;
    request[1] = handle->node_address;
    request[2] = (uint8_t)(reg_addr | TMC2209_WRITE_BIT);
    request[3] = (uint8_t)(data >> 24);
    request[4] = (uint8_t)(data >> 16);
    request[5] = (uint8_t)(data >> 8);
    request[6] = (uint8_t)(data);
    request[7] = tmc2209_crc(request, sizeof(request) - 1);

    status = handle->bus->write(handle->bus->ctx, request, sizeof(request),
                                TMC2209_TIMEOUT_MS);

    return status;
}


tmc2209_status_t tmc2209_init(tmc2209_handle_t *handle, const tmc2209_bus_t *bus, uint8_t node_address)
{
    /* Check handle */
    if (handle == NULL)
    {
        return TMC2209_ERR_PARAM;
    }

    /* Check bus and its functions */
    if ((bus == NULL) ||
        (bus->read == NULL) ||
        (bus->write == NULL))
    {
        return TMC2209_ERR_PARAM;
    }

    /* Check node address */
    if (node_address > TMC2209_NODE_ADDR_MAX)
    {
        return TMC2209_ERR_PARAM;
    }

    /* Store the bus and node address */
    handle->bus = bus;
    handle->node_address = node_address;

    return TMC2209_OK;
}

tmc2209_status_t tmc2209_read_reg(const tmc2209_handle_t *handle, uint8_t reg_addr, uint32_t *data)
{

    uint8_t request[TMC2209_READ_REQ_LEN];
    uint8_t reply[TMC2209_READ_REPLY_LEN];
    tmc2209_status_t status;

    if ((handle == NULL) || (data == NULL) ||
        (reg_addr > TMC2209_REG_ADDR_MAX))
    {
        return TMC2209_ERR_PARAM;
    }

    /* Assemble read datagram according to Section 4.1.2 */
    request[0] = TMC2209_SYNC;
    request[1] = handle->node_address;
    request[2] = reg_addr;
    request[3] = tmc2209_crc(request, sizeof(request) - 1);

    status = handle->bus->read(handle->bus->ctx, request, sizeof(request),
                               reply, sizeof(reply), TMC2209_TIMEOUT_MS);

    if (status != TMC2209_OK)
    {
        return status;
    }

    /* Check CRC first  */
    if (reply[7] != tmc2209_crc(reply, sizeof(reply) - 1))
    {
        return TMC2209_ERR_CHECKSUM;
    }

    if ((reply[0] != TMC2209_SYNC) ||
        (reply[1] != TMC2209_MASTER_ADDR) ||
        (reply[2] != reg_addr))
    {
        return TMC2209_ERR_REPLY;
    }

    /* Highest byte sent first */
    *data = (((uint32_t)reply[3] << 24) |
             ((uint32_t)reply[4] << 16) |
             ((uint32_t)reply[5] << 8)  |
             ((uint32_t)reply[6]));

    return TMC2209_OK;
}

tmc2209_status_t tmc2209_write_reg(const tmc2209_handle_t *handle, uint8_t reg_addr, uint32_t data)
{
    tmc2209_status_t status;
    uint32_t ifcnt_initial;
    uint32_t ifcnt_new;

    if ((handle == NULL) || (reg_addr > TMC2209_REG_ADDR_MAX))
    {
        return TMC2209_ERR_PARAM;
    }

    status = tmc2209_read_reg(handle, TMC2209_REG_IFCNT, &ifcnt_initial);

    if (status != TMC2209_OK)
    {
        return status;
    }

    status = tmc2209_send_write_frame(handle, reg_addr, data);

    if (status != TMC2209_OK)
    {
        return status;
    }

    status = tmc2209_read_reg(handle, TMC2209_REG_IFCNT, &ifcnt_new);

    if (status != TMC2209_OK)
    {
        return status;
    }

     /* The uint8_t cast makes 255 + 1 wrap to 0, as the chip's counter does */
    if ((ifcnt_new & 0xFFU) != (uint8_t)(ifcnt_initial + 1U))
    {
        return TMC2209_ERR_WRITE;
    }

    return TMC2209_OK;
}
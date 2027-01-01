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
#define TMC2209_SYNC                    0x05U
#define TMC2209_MASTER_ADDR             0xFFU   /* Address in every read reply */
#define TMC2209_READ_REQ_LEN            4U      /* Sync, node, register, CRC */
#define TMC2209_READ_REPLY_LEN          8U      /* Sync, 0xFF, register, data x4, CRC */
#define TMC2209_WRITE_REQ_LEN           8U      /* Sync, node, register, data x4, CRC */
#define TMC2209_WRITE_BIT               0x80U   /* Bit 7 is set in register
                                                 address for write */

#define TMC2209_TIMEOUT_MS              20U
#define TMC2209_NODE_ADDR_MAX           3U
#define TMC2209_REG_ADDR_MAX            0x7FU   /* Bit 7 is the write flag */

#define TMC2209_SENDDELAY_MIN           2U
#define TMC2209_SENDDELAY_MAX           15U

#define TMC2209_IHOLD_IRUN_MAX          31U
#define TMC2209_IHOLD_DELAY_MAX         15U

#define TMC2209_CHOPCONF_MRES_MAX       8U
#define TMC2209_CHOPCONF_TOFF_DEFAULT   3U
#define TMC2209_CHOPCONF_HSTRT_DEFAULT  5U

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

/*
 * Builds the whole GCONF value, then writes it once. Every bit not set here
 * is written as 0: StealthChop on, external sense resistors, INDEX pin at its
 * default output, test mode off.
 *
 * The caller must check that config isn't NULL.
 */
static tmc2209_status_t tmc2209_setup_gconf(const tmc2209_handle_t *handle,
                                            const tmc2209_config_t *config)
{
    uint32_t gconf = 0U;

    /* Fixed: the same for every application */

    /* The PDN_UART pin carries the UART, so turn off its power-down job */
    gconf |= TMC2209_GCONF_PDN_DISABLE_Msk;

    /* MS1 and MS2 set the node address, so take microstepping from MRES */
    gconf |= TMC2209_GCONF_MSTEP_REG_SELECT_Msk;

    /* On after a chip reset; starting from 0 would turn it off */
    gconf |= TMC2209_GCONF_MULTISTEP_FILT_Msk;

    /* Chosen by the application */

    if (config->scale_current_by_vref)
    {
        gconf |= TMC2209_GCONF_I_SCALE_ANALOG_Msk;
    }

    if (config->reverse_direction)
    {
        gconf |= TMC2209_GCONF_SHAFT_Msk;
    }

    return tmc2209_write_reg(handle, TMC2209_REG_GCONF, gconf);
}

/*
 * Builds the NODECONF value. Corresponds to the time it takes for TMC2209 to
 * respond to a message. Don't use 8 bit times in multi-node setups.
 * 
 * The caller must check that config isn't NULL.
*/
static tmc2209_status_t tmc2209_setup_nodeconf(const tmc2209_handle_t *handle,
                                               const tmc2209_config_t *config)
{
    uint32_t delay = (uint32_t)config->reply_delay;

    /* 0 is also what a forgotten field holds */
    if ((delay < TMC2209_SENDDELAY_MIN) || (delay > TMC2209_SENDDELAY_MAX))
    {
        return TMC2209_ERR_PARAM;
    }

    return tmc2209_write_reg(handle, TMC2209_REG_NODECONF,
                             delay << TMC2209_NODECONF_SENDDELAY_Pos);
}

/*
 * Builds the IHOLD_IRUN value. Controls the motor current while it is
 * standstill or while its running.
 * 
 * Also controls the ramp down delay from running to standstill (IHOLD_DELAY).
 * A value of 0 will result in instant power down while values 1..15 result in
 * a smoother transition.
 * 
 * The caller must check that config isn't NULL.
 */
static tmc2209_status_t tmc2209_setup_ihold_irun(const tmc2209_handle_t *handle,
                                                 const tmc2209_config_t *config)
{
    uint32_t ihold_irun = 0U;

    if (((config->standstill_current) > TMC2209_IHOLD_IRUN_MAX) ||
        ((config->run_current) > TMC2209_IHOLD_IRUN_MAX) ||
        ((config->run_to_standstill_delay) > TMC2209_IHOLD_DELAY_MAX))
    {
        return TMC2209_ERR_PARAM;
    }

    ihold_irun |= ((uint32_t)(config->standstill_current)) << TMC2209_IHOLD_IRUN_IHOLD_Pos;
    ihold_irun |= ((uint32_t)(config->run_current)) << TMC2209_IHOLD_IRUN_IRUN_Pos;
    ihold_irun |= ((uint32_t)(config->run_to_standstill_delay)) << TMC2209_IHOLD_IRUN_IHOLD_DELAY_Pos;

    return tmc2209_write_reg(handle, TMC2209_REG_IHOLD_IRUN, ihold_irun);
}

/*
 * Builds the CHOPCONF value. Sets the microstep resolution and controls how the 
 * driver controls the current in the motor coils.
 * 
 * The caller must check that config isn't NULL.
*/
static tmc2209_status_t tmc2209_setup_chopconf(const tmc2209_handle_t *handle,
                                               const tmc2209_config_t *config)
{
    uint32_t chopconf = 0U;

    if (config->microstep_res > TMC2209_CHOPCONF_MRES_MAX)
    {
        return TMC2209_ERR_PARAM;
    }

    /* Fixed same for every application */

    /* Extrapolates MRES for the smoothest motor operation */
    chopconf |= TMC2209_CHOPCONF_INTPOL_Msk;

    /* TOFF enables the driver and controls decay phase */
    chopconf |= TMC2209_CHOPCONF_TOFF_DEFAULT << TMC2209_CHOPCONF_TOFF_Pos;

    /* Only used by SpreadCycle, which is off. Keep the reset value. */
    chopconf |= TMC2209_CHOPCONF_HSTRT_DEFAULT << TMC2209_CHOPCONF_HSTRT_Pos;

    chopconf |= (config->microstep_res) << TMC2209_CHOPCONF_MRES_Pos;

    if (config->low_current_range)
    {
        chopconf |= TMC2209_CHOPCONF_VSENSE_Msk;
    }

    return tmc2209_write_reg(handle, TMC2209_REG_CHOPCONF, chopconf);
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

tmc2209_status_t tmc2209_setup(tmc2209_handle_t *handle, const tmc2209_config_t *config, tmc2209_ioin_t *ioin)
{
    tmc2209_status_t status;

    /* Check handle */
    if ((handle == NULL) || (config == NULL) || (ioin == NULL))
    {
        return TMC2209_ERR_PARAM;
    }

    status = tmc2209_read_ioin(handle, ioin);

    if (status != TMC2209_OK)
    {
        return status;
    }

    /* Library is written for version = 0x21 */
    if (ioin->version != TMC2209_IOIN_VERSION_Num)
    {
        return TMC2209_ERR_CHIP_VER;
    }

    /* Ensure every later read uses a safe reply delay */
    status = tmc2209_setup_nodeconf(handle, config);

    if (status != TMC2209_OK)
    {
        return status;
    }

    status = tmc2209_setup_gconf(handle, config);

    if (status != TMC2209_OK)
    {
        return status;
    }

    status = tmc2209_setup_ihold_irun(handle, config);

    if (status != TMC2209_OK)
    {
        return status;
    }

    status = tmc2209_setup_chopconf(handle, config);

    if (status != TMC2209_OK)
    {
        return status;
    }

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

tmc2209_status_t tmc2209_read_ioin(const tmc2209_handle_t *handle, tmc2209_ioin_t *ioin)
{
    tmc2209_status_t status;
    uint32_t ioin_raw = 0U;

    if ((handle == NULL) || (ioin == NULL))
    {
        return TMC2209_ERR_PARAM;
    }

    status = tmc2209_read_reg(handle, TMC2209_REG_IOIN, &ioin_raw);

    if (status != TMC2209_OK)
    {
        return status;
    }

    ioin->enn = (bool)(ioin_raw & TMC2209_IOIN_ENN_Msk);
    ioin->ms1 = (bool)(ioin_raw & TMC2209_IOIN_MS1_Msk);
    ioin->ms2 = (bool)(ioin_raw & TMC2209_IOIN_MS2_Msk);
    ioin->diag = (bool)(ioin_raw & TMC2209_IOIN_DIAG_Msk);
    ioin->pdn_uart = (bool)(ioin_raw & TMC2209_IOIN_PDN_UART_Msk);
    ioin->step = (bool)(ioin_raw & TMC2209_IOIN_STEP_Msk);
    ioin->spread_en = (bool)(ioin_raw & TMC2209_IOIN_SPREAD_EN_Msk);
    ioin->dir = (bool)(ioin_raw & TMC2209_IOIN_DIR_Msk);
    ioin->version = (uint8_t)(ioin_raw >> TMC2209_IOIN_VERSION_Pos);

    return TMC2209_OK;
}

tmc2209_status_t tmc2209_read_gstat(const tmc2209_handle_t *handle, tmc2209_gstat_t *gstat)
{
    tmc2209_status_t status;
    uint32_t gstat_raw = 0U;

    if ((handle == NULL) || (gstat == NULL))
    {
        return TMC2209_ERR_PARAM;
    }

    status = tmc2209_read_reg(handle, TMC2209_REG_GSTAT, &gstat_raw);

    if (status != TMC2209_OK)
    {
        return status;
    }

    gstat->reset = (bool)(gstat_raw & TMC2209_GSTAT_RESET_Msk);
    gstat->drv_err = (bool)(gstat_raw & TMC2209_GSTAT_DRV_ERR_Msk);
    gstat->uv_cp= (bool)(gstat_raw & TMC2209_GSTAT_UV_CP_Msk);

    return TMC2209_OK;
}

tmc2209_status_t tmc2209_clear_gstat(const tmc2209_handle_t *handle, const tmc2209_gstat_t *gstat)
{
    uint32_t gstat_raw = 0U;

    if ((handle == NULL) || (gstat == NULL))
    {
        return TMC2209_ERR_PARAM;
    }

    /* uv_cp flag is not latched and doesn't need to be cleared */
    if (gstat->reset)
    {
        gstat_raw |= TMC2209_GSTAT_RESET_Msk;
    }

    if (gstat->drv_err)
    {
        gstat_raw |= TMC2209_GSTAT_DRV_ERR_Msk;
    }

    return tmc2209_write_reg(handle, TMC2209_REG_GSTAT, gstat_raw);
}

tmc2209_status_t tmc2209_read_drv_status(const tmc2209_handle_t *handle, tmc2209_drv_status_t *drv_status)
{
    tmc2209_status_t status;
    uint32_t drv_status_raw = 0U;

    if ((handle == NULL) || (drv_status == NULL))
    {
        return TMC2209_ERR_PARAM;
    }

    status = tmc2209_read_reg(handle, TMC2209_REG_DRV_STATUS, &drv_status_raw);

    if (status != TMC2209_OK)
    {
        return status;
    }

    drv_status->stst = (bool)(drv_status_raw & TMC2209_DRV_STATUS_STST_Msk);
    drv_status->stealth = (bool)(drv_status_raw & TMC2209_DRV_STATUS_STEALTH_Msk);
    drv_status->cs_actual = (uint8_t)((drv_status_raw & TMC2209_DRV_STATUS_CS_ACTUAL_Msk)>>
                            TMC2209_DRV_STATUS_CS_ACTUAL_Pos);
    drv_status->t157 = (bool)(drv_status_raw & TMC2209_DRV_STATUS_T157_Msk);
    drv_status->t150 = (bool)(drv_status_raw & TMC2209_DRV_STATUS_T150_Msk);
    drv_status->t143 = (bool)(drv_status_raw & TMC2209_DRV_STATUS_T143_Msk);
    drv_status->t120 = (bool)(drv_status_raw & TMC2209_DRV_STATUS_T120_Msk);
    drv_status->olb = (bool)(drv_status_raw & TMC2209_DRV_STATUS_OLB_Msk);
    drv_status->ola = (bool)(drv_status_raw & TMC2209_DRV_STATUS_OLA_Msk);
    drv_status->s2vsb = (bool)(drv_status_raw & TMC2209_DRV_STATUS_S2VSB_Msk);
    drv_status->s2vsa = (bool)(drv_status_raw & TMC2209_DRV_STATUS_S2VSA_Msk);
    drv_status->s2gb = (bool)(drv_status_raw & TMC2209_DRV_STATUS_S2GB_Msk);
    drv_status->s2ga = (bool)(drv_status_raw & TMC2209_DRV_STATUS_S2GA_Msk);
    drv_status->ot = (bool)(drv_status_raw & TMC2209_DRV_STATUS_OT_Msk);
    drv_status->otpw = (bool)(drv_status_raw & TMC2209_DRV_STATUS_OTPW_Msk);

    return TMC2209_OK;
}
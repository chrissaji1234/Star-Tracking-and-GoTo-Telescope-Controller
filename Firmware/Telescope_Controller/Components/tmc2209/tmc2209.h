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
 * different architectures.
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
#include <stdbool.h>
#include "tmc2209_regs.h"

/** Return status values */
typedef enum
{
    TMC2209_OK = 0,         /**< Success */
    TMC2209_ERR_PARAM,      /**< NULL pointer or argument out of range */
    TMC2209_ERR_TIMEOUT,    /**< Too few bytes arrived in time */
    TMC2209_ERR_BUS,        /**< UART error such as overrun or framing */
    TMC2209_ERR_CHECKSUM,   /**< A reply's CRC is wrong */
    TMC2209_ERR_REPLY,      /**< Reply has wrong sync, address or register */
    TMC2209_ERR_WRITE,      /**< Write not accepted (IFCNT didn't go up) */
    TMC2209_ERR_CHIP_VER    /**< Unknown or wrong chip version */
} tmc2209_status_t;

/** Reply delay for read access */
typedef enum
{
    TMC2209_REPLY_DELAY_24_BITS = 3,    /**< 3*8 bit times */
    TMC2209_REPLY_DELAY_40_BITS = 5,    /**< 5*8 bit times */
    TMC2209_REPLY_DELAY_56_BITS = 7,    /**< 7*8 bit times */
    TMC2209_REPLY_DELAY_72_BITS = 9,    /**< 9*8 bit times */
    TMC2209_REPLY_DELAY_88_BITS = 11,   /**< 11*8 bit times */
    TMC2209_REPLY_DELAY_104_BITS = 13,  /**< 13*8 bit times */
    TMC2209_REPLY_DELAY_120_BITS = 15,  /**< 15*8 bit times */
} tmc2209_reply_delay_t;

/** Microstep resolution settings */
typedef enum
{
    TMC2209_MRES_STEP_256 = 0,
    TMC2209_MRES_STEP_128,
    TMC2209_MRES_STEP_64,
    TMC2209_MRES_STEP_32,
    TMC2209_MRES_STEP_16,
    TMC2209_MRES_STEP_8,
    TMC2209_MRES_STEP_4,
    TMC2209_MRES_STEP_2,
    TMC2209_MRES_STEP_FULLSTEP
} tmc2209_mres_step_t;

/**
 * @brief Bus interface
 *
 * The driver never touches a UART. It builds every datagram (sync, node,
 * register, data, CRC) and checks every reply; the caller supplies these two
 * functions to move the bytes.
 *
 * Every implementation must follow these rules:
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

    void *ctx;  /**< Port-private: UART handle, flags, mutex */
} tmc2209_bus_t;

typedef struct
{
    const tmc2209_bus_t *bus;
    uint8_t node_address;
} tmc2209_handle_t;

/**
 * @brief Startup settings the application chooses for one chip
 *
 * Each motor can have its own. Settings that are the same for every
 * application aren't listed here; the driver writes those itself.
 */
typedef struct
{
    bool scale_current_by_vref;         /**< GCONF.I_scale_analog - true: the
                                             VREF pin also scales the motor
                                             current. false: only software
                                             sets it */
    bool reverse_direction;             /**< GCONF.shaft - true: the motor turns
                                             the other way for the same DIR
                                             level. false: normal direction */
    tmc2209_reply_delay_t reply_delay;  /**< NODECONF.SENDDELAY - how long the
                                             chip waits before it answers a
                                             read */
    uint8_t standstill_current;         /**< IHOLD_IRUN.IHOLD - current while
                                             stopped. 0...31: 1/32 to 32/32 of
                                             the maximum */
    uint8_t run_current;                /**< IHOLD_IRUN.IRUN - current while
                                             moving. 0...31: 1/32 to 32/32 of
                                             the maximum */
    uint8_t run_to_standstill_delay;    /**< IHOLD_IRUN.IHOLDDELAY - 0: drop to
                                             the standstill current at once.
                                             1...15: ramp down, higher is
                                             slower */
    tmc2209_mres_step_t microstep_res;  /**< CHOPCONF.MRES - microsteps per
                                             full step */
    bool low_current_range;             /**< CHOPCONF.vsense - true: lower
                                             maximum current (180 mV across the
                                             sense resistor). false: higher
                                             maximum current (325 mV) */
} tmc2209_config_t;

/**
 * @brief Holds the values of register IOIN
 *
 * Contains the state and version number of the driver.
 * True means the pin is high and ENN high means the motor is off.
 */
typedef struct
{
    bool enn;
    bool ms1;
    bool ms2;
    bool diag;
    bool pdn_uart;
    bool step;
    bool spread_en;
    bool dir;
    uint8_t version;
} tmc2209_ioin_t;

/**
 * @brief Holds the values of register GSTAT
 *
 * Holds information if the chip has reset or hit a fault
 * True means the value is high
 */
typedef struct
{
    bool reset;         /**< Indicates that the IC has been reset since the last read
                             access to GSTAT */
    bool drv_err;       /**< Indicates that the driver has been shut down due to
                             overtemperature or short circuit detection since the
                             last read access. The flag can only be cleared when
                             all error conditions are cleared. */
    bool uv_cp;         /**< Indicates an undervoltage on the charge pump.
                             the driver is disabled in this case. The flag is
                             not latched and does not need to be cleared. */
} tmc2209_gstat_t;

/**
 * @brief Holds the values of register DRV_STATUS
 * 
 * Holds information about specific fault statuses of driver
 * True means the value is high
 */
typedef struct
{
    bool stst;          /**< Standstill indicator */
    bool stealth;       /**< StealthChop indicator */
    uint8_t cs_actual;  /**< Current setting in use right now, not amps.
                             0...31: 1/32 to 32/32 of the maximum, the same
                             scale as run_current and standstill_current */
    bool t157;          /**< Temperature greater than 157 degrees Celsius */
    bool t150;          /**< Temperature greater than 150 degrees Celsius */
    bool t143;          /**< Temperature greater than 143 degrees Celsius */
    bool t120;          /**< Temperature greater than 120 degrees Celsius */
    bool olb;           /**< Open load indicator phase B. Only trust it during
                             slow motion: it can be wrong at standstill and in
                             fast motion */
    bool ola;           /**< Open load indicator phase A. Same limits as olb */
    bool s2vsb;         /**< Low side short indicator phase B */
    bool s2vsa;         /**< Low side short indicator phase A */
    bool s2gb;          /**< Short to ground indicator phase B */
    bool s2ga;          /**< Short to ground indicator phase A */
    bool ot;            /**< Overtemperature flag */
    bool otpw;          /**< Overtemperature pre-warning flag */
} tmc2209_drv_status_t;


/**
 * @brief  Set up a driver handle.
 *
 * Checks and stores the arguments. Sends nothing to the chip.
 *
 * @param[out] handle        Handle to set up.
 * @param[in]  bus           Bus to use. Must outlive the handle.
 * @param[in]  node_address  Node address, 0 to 3, set by the MS1 (bit 0) and
 *                           MS2 (bit 1) pins.
 *
 * @retval TMC2209_OK         The handle is ready to use.
 * @retval TMC2209_ERR_PARAM  A pointer is NULL, a bus function is NULL, or
 *                            node_address is above 3.
 */
tmc2209_status_t tmc2209_init(tmc2209_handle_t *handle, const tmc2209_bus_t *bus, uint8_t node_address);

/**
 * @brief  Set up TMC2209 startup configuration
 *
 * Registers are checked and written one at a time, so after any error the chip
 * may be only partly set up. This driver doesn't control the ENN pin: keep it
 * high (motor off) until this function has returned TMC2209_OK.
 * 
 * @param[in]  handle   Handle set up by tmc2209_init().
 * @param[in]  config   Configuration settings
 * @param[out] ioin     State of all input pins and version number of driver
 * 
 * @retval TMC2209_OK            The configuration was successfully set
 * @retval TMC2209_ERR_PARAM     A pointer is NULL, or a setting is out of range.
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer an IFCNT read, or the
 *                               frame's echo didn't arrive in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  An IFCNT reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     An IFCNT reply has the wrong sync, address or
 *                               register.
 * @retval TMC2209_ERR_WRITE     IFCNT didn't go up by one, so the chip didn't
 *                               accept the write.
 * @retval TMC2209_ERR_CHIP_VER  Unknown or wrong chip version
 */
tmc2209_status_t tmc2209_setup(tmc2209_handle_t *handle, const tmc2209_config_t *config, tmc2209_ioin_t *ioin);

/**
 * @brief  Read one register.
 *
 * @param[in]  handle    Handle set up by tmc2209_init().
 * @param[in]  reg_addr  Register address (TMC2209_REG_*), at most 0x7F.
 * @param[out] data      Register value. Written only on TMC2209_OK.
 *
 * @retval TMC2209_OK            The register was read.
 * @retval TMC2209_ERR_PARAM     A pointer is NULL, or reg_addr is above 0x7F.
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  The reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     The reply isn't the one expected: wrong sync,
 *                               address or register.
 */
tmc2209_status_t tmc2209_read_reg(const tmc2209_handle_t *handle, uint8_t reg_addr, uint32_t *data);

/**
 * @brief  Write one register and check that the chip accepted it.
 *
 * The chip never answers a write. It adds one to IFCNT for each write it
 * accepts, so this function reads IFCNT before and after sending the frame.
 * One call is three bus transactions: read, write, read.
 *
 * If an IFCNT read fails after the frame was sent, the write may or may not
 * have reached the chip.
 *
 * @param[in] handle    Handle set up by tmc2209_init().
 * @param[in] reg_addr  Register address (TMC2209_REG_*), at most 0x7F.
 * @param[in] data      Value to write.
 *
 * @retval TMC2209_OK            The chip accepted the write.
 * @retval TMC2209_ERR_PARAM     handle is NULL, or reg_addr is above 0x7F.
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer an IFCNT read, or the
 *                               frame's echo didn't arrive in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  An IFCNT reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     An IFCNT reply has the wrong sync, address or
 *                               register.
 * @retval TMC2209_ERR_WRITE     IFCNT didn't go up by one, so the chip didn't
 *                               accept the write.
 */
tmc2209_status_t tmc2209_write_reg(const tmc2209_handle_t *handle, uint8_t reg_addr, uint32_t data);

/**
 * @brief  Reads the values of the IOIN register
 *
 * @param[in]  handle    Handle set up by tmc2209_init().
 * @param[out] ioin      Holds values of ioin register.
 *
 * @retval TMC2209_OK            The chip returned the values of IOIN
 * @retval TMC2209_ERR_PARAM     handle or ioin is NULL
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  The reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     The reply isn't the one expected: wrong sync,
 *                               address or register.
 */
tmc2209_status_t tmc2209_read_ioin(const tmc2209_handle_t *handle, tmc2209_ioin_t *ioin);

/**
 * @brief  Reads the values of the GSTAT register
 * 
 * @param[in]  handle   Handle set up by tmc2209_init().
 * @param[out] gstat    Holds values of gstat register.
 * 
 * @retval TMC2209_OK            The chip returned the values of GSTAT
 * @retval TMC2209_ERR_PARAM     handle or gstat is NULL
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  The reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     The reply isn't the one expected: wrong sync,
 *                               address or register.
 */
tmc2209_status_t tmc2209_read_gstat(const tmc2209_handle_t *handle, tmc2209_gstat_t *gstat);

/**
 * @brief  Clear flags in the GSTAT register
 *
 * Clears every flag that is true in gstat and leaves the others alone. To clear
 * what you just read, pass in the struct from tmc2209_read_gstat() without
 * changing it.
 *
 * The drv_err flag can only be cleared when all error conditions have been
 * cleared.
 *
 * The uv_cp flag is not latched and thus doesn't need to be cleared, so this
 * function ignores it.
 *
 * @param[in] handle    Handle set up by tmc2209_init().
 * @param[in] gstat     Flags to clear: true clears a flag, false leaves it.
 * 
 * @retval TMC2209_OK            The chip accepted the write.
 * @retval TMC2209_ERR_PARAM     handle or gstat is NULL.
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer an IFCNT read, or the
 *                               frame's echo didn't arrive in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  An IFCNT reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     An IFCNT reply has the wrong sync, address or
 *                               register.
 * @retval TMC2209_ERR_WRITE     IFCNT didn't go up by one, so the chip didn't
 *                               accept the write.
 */
tmc2209_status_t tmc2209_clear_gstat(const tmc2209_handle_t *handle, const tmc2209_gstat_t *gstat);

/**
 * @brief  Reads the values of the DRV_STATUS register
 *
 * @param[in]  handle       Handle set up by tmc2209_init().
 * @param[out] drv_status   Holds values of DRV_STATUS register.
 *
 * @retval TMC2209_OK            The chip returned the values of DRV_STATUS
 * @retval TMC2209_ERR_PARAM     handle or drv_status is NULL
 * @retval TMC2209_ERR_TIMEOUT   The chip didn't answer in time.
 * @retval TMC2209_ERR_BUS       The UART reported an error.
 * @retval TMC2209_ERR_CHECKSUM  The reply's CRC is wrong.
 * @retval TMC2209_ERR_REPLY     The reply isn't the one expected: wrong sync,
 *                               address or register.
 */
tmc2209_status_t tmc2209_read_drv_status(const tmc2209_handle_t *handle, tmc2209_drv_status_t *drv_status);

#endif /* TMC2209_H */


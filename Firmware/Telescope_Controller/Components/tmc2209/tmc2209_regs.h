/**
 ******************************************************************************
 * @file    tmc2209_regs.h
 * @brief   TMC2209 register addresses and bit fields.
 ******************************************************************************
 *
 * Source: TMC2209 Datasheet Rev 1.09 (2023-FEB-16), section 5 "Register Map"
 * (Docs/TMC2209_Reference_Manual.pdf).
 *
 * Register groups, in datasheet order:
 *   5.1  General configuration (0x00-0x07): global settings and status
 *        flags, write counter, UART reply delay, OTP access, input pin
 *        states and chip version.
 *   5.2  Velocity dependent control (0x10-0x13, 0x22): motor current and
 *        standstill reduction, StealthChop/SpreadCycle switch-over speed,
 *        internal step generator.
 *   5.3  StallGuard and CoolStep (0x14, 0x40-0x42): sensorless stall
 *        detection and adaptive motor current.
 *   5.4  Sequencer (0x6A-0x6B): microstep table position and coil
 *        currents; read only.
 *   5.5  Chopper control (0x6C, 0x6F-0x72): StealthChop2 and SpreadCycle
 *        tuning, braking and freewheeling, diagnostics, driver enable.
 *
 * Naming (the same style as ST's CMSIS headers):
 *   TMC2209_REG_<reg>              register address
 *   TMC2209_<reg>_<field>_Pos      bit number of the field's lowest bit
 *   TMC2209_<reg>_<field>_Msk      field mask, already shifted into place
 *
 * Access (the datasheet's notation):
 *   R      read only
 *   W      write only; it can't be read back, so the driver keeps a copy
 *   R/W    read and write
 *   R+WC   read; write 1 to a flag bit to clear it
 *
 * Every register address is listed. For now, bit fields are listed only for
 * registers the driver uses.
 *
 * All registers reset to 0 at power-up unless the datasheet notes otherwise.
 *
 * The addresses here are read addresses. A write sets bit 7 (0x80), which is
 * part of the UART datagram, so tmc2209.c adds it.
 *
 */
#ifndef TMC2209_REGS_H
#define TMC2209_REGS_H

/* --- Register Addresses --- */

/* General Configuration */
#define TMC2209_REG_GCONF           0x00U   /* R/W, 10-bit */
#define TMC2209_REG_GSTAT           0x01U   /* R+WC, 3-bit */
#define TMC2209_REG_IFCNT           0x02U   /* R, 8-bit */
#define TMC2209_REG_NODECONF        0x03U   /* W, 4-bit */
#define TMC2209_REG_OTP_PROG        0x04U   /* W, 16-bit */
#define TMC2209_REG_OTP_READ        0x05U   /* R, 24-bit */
#define TMC2209_REG_IOIN            0x06U   /* R, 10+8-bit */
#define TMC2209_REG_FACTORY_CONF    0x07U   /* R/W, 5+2-bit */

/* Velocity Dependent Control */
#define TMC2209_REG_IHOLD_IRUN      0x10U   /* W, 5+5+4-bit */
#define TMC2209_REG_TPOWERDOWN      0x11U   /* W, 8-bit */
#define TMC2209_REG_TSTEP           0x12U   /* R, 20-bit */
#define TMC2209_REG_TPWMTHRS        0x13U   /* W, 20-bit */
#define TMC2209_REG_VACTUAL         0x22U   /* W, 24-bit */

/* StallGuard Control */
#define TMC2209_REG_TCOOLTHRS       0x14U   /* W, 20-bit */
#define TMC2209_REG_SGTHRS          0x40U   /* W, 8-bit */
#define TMC2209_REG_SG_RESULT       0x41U   /* R, 10-bit */
#define TMC2209_REG_COOLCONF        0x42U   /* W, 16-bit */

/* Sequencer Registers */
#define TMC2209_REG_MSCNT           0x6AU   /* R, 10-bit */
#define TMC2209_REG_MSCURACT        0x6BU   /* R, 9+9-bit */

/* Chopper Control Registers */
#define TMC2209_REG_CHOPCONF        0x6CU   /* R/W, 32-bit */
#define TMC2209_REG_DRV_STATUS      0x6FU   /* R, 32-bit */
#define TMC2209_REG_PWMCONF         0x70U   /* R/W, 22-bit */
#define TMC2209_REG_PWM_SCALE       0x71U   /* R, 9+8-bit */
#define TMC2209_REG_PWM_AUTO        0x72U   /* R, 8+8-bit */

/* --- GCONF (0x00) ---
 * Doesn't reset to 0: I_SCALE_ANALOG and MULTISTEP_FILT reset to 1, and
 * INTERNAL_RSENSE and EN_SPREAD_CYCLE are loaded from OTP.
 */
#define TMC2209_GCONF_I_SCALE_ANALOG_Pos    (0U)
#define TMC2209_GCONF_I_SCALE_ANALOG_Msk    (0x1UL << TMC2209_GCONF_I_SCALE_ANALOG_Pos)
#define TMC2209_GCONF_INTERNAL_RSENSE_Pos   (1U)
#define TMC2209_GCONF_INTERNAL_RSENSE_Msk   (0x1UL << TMC2209_GCONF_INTERNAL_RSENSE_Pos)
#define TMC2209_GCONF_EN_SPREAD_CYCLE_Pos   (2U)
#define TMC2209_GCONF_EN_SPREAD_CYCLE_Msk   (0x1UL << TMC2209_GCONF_EN_SPREAD_CYCLE_Pos)
#define TMC2209_GCONF_SHAFT_Pos             (3U)
#define TMC2209_GCONF_SHAFT_Msk             (0x1UL << TMC2209_GCONF_SHAFT_Pos)
#define TMC2209_GCONF_INDEX_OTPW_Pos        (4U)
#define TMC2209_GCONF_INDEX_OTPW_Msk        (0x1UL << TMC2209_GCONF_INDEX_OTPW_Pos)
#define TMC2209_GCONF_INDEX_STEP_Pos        (5U)
#define TMC2209_GCONF_INDEX_STEP_Msk        (0x1UL << TMC2209_GCONF_INDEX_STEP_Pos)
#define TMC2209_GCONF_PDN_DISABLE_Pos       (6U)
#define TMC2209_GCONF_PDN_DISABLE_Msk       (0x1UL << TMC2209_GCONF_PDN_DISABLE_Pos)
#define TMC2209_GCONF_MSTEP_REG_SELECT_Pos  (7U)
#define TMC2209_GCONF_MSTEP_REG_SELECT_Msk  (0x1UL << TMC2209_GCONF_MSTEP_REG_SELECT_Pos)
#define TMC2209_GCONF_MULTISTEP_FILT_Pos    (8U)
#define TMC2209_GCONF_MULTISTEP_FILT_Msk    (0x1UL << TMC2209_GCONF_MULTISTEP_FILT_Pos)
#define TMC2209_GCONF_TEST_MODE_Pos         (9U)
#define TMC2209_GCONF_TEST_MODE_Msk         (0x1UL << TMC2209_GCONF_TEST_MODE_Pos)

/* --- GSTAT (0x01) --- */
#define TMC2209_GSTAT_RESET_Pos             (0U)
#define TMC2209_GSTAT_RESET_Msk             (0x1UL << TMC2209_GSTAT_RESET_Pos)
#define TMC2209_GSTAT_DRV_ERR_Pos           (1U)
#define TMC2209_GSTAT_DRV_ERR_Msk           (0x1UL << TMC2209_GSTAT_DRV_ERR_Pos)
#define TMC2209_GSTAT_UV_CP_Pos             (2U)
#define TMC2209_GSTAT_UV_CP_Msk             (0x1UL << TMC2209_GSTAT_UV_CP_Pos)

/* --- IFCNT (0x02) --- */
/* No bit fields */

/* --- NODECONF (0x03) --- */
#define TMC2209_NODECONF_SENDDELAY_Pos      (8U)
#define TMC2209_NODECONF_SENDDELAY_Msk      (0xFUL << TMC2209_NODECONF_SENDDELAY_Pos)

/* --- OTP_PROG (0x04) --- */
/* Fields not defined */

/* --- OTP_READ (0x05) --- */
/* Fields not defined */

/* --- IOIN (0x06) --- */
#define TMC2209_IOIN_ENN_Pos                (0U)
#define TMC2209_IOIN_ENN_Msk                (0x1UL << TMC2209_IOIN_ENN_Pos)
#define TMC2209_IOIN_MS1_Pos                (2U)
#define TMC2209_IOIN_MS1_Msk                (0x1UL << TMC2209_IOIN_MS1_Pos)
#define TMC2209_IOIN_MS2_Pos                (3U)
#define TMC2209_IOIN_MS2_Msk                (0x1UL << TMC2209_IOIN_MS2_Pos)
#define TMC2209_IOIN_DIAG_Pos               (4U)
#define TMC2209_IOIN_DIAG_Msk               (0x1UL << TMC2209_IOIN_DIAG_Pos)
#define TMC2209_IOIN_PDN_UART_Pos           (6U)
#define TMC2209_IOIN_PDN_UART_Msk           (0x1UL << TMC2209_IOIN_PDN_UART_Pos)
#define TMC2209_IOIN_STEP_Pos               (7U)
#define TMC2209_IOIN_STEP_Msk               (0x1UL << TMC2209_IOIN_STEP_Pos)
#define TMC2209_IOIN_SPREAD_EN_Pos          (8U)
#define TMC2209_IOIN_SPREAD_EN_Msk          (0x1UL << TMC2209_IOIN_SPREAD_EN_Pos)
#define TMC2209_IOIN_DIR_Pos                (9U)
#define TMC2209_IOIN_DIR_Msk                (0x1UL << TMC2209_IOIN_DIR_Pos)
#define TMC2209_IOIN_VERSION_Pos            (24U)
#define TMC2209_IOIN_VERSION_Msk            (0xFFUL << TMC2209_IOIN_VERSION_Pos)
#define TMC2209_IOIN_VERSION_Num            (0x21U)

/* --- FACTORY_CONF (0x07) --- */
/* Fields not defined */

/* --- IHOLD_IRUN (0x10) --- */
#define TMC2209_IHOLD_IRUN_IHOLD_Pos        (0U)
#define TMC2209_IHOLD_IRUN_IHOLD_Msk        (0x1FUL << TMC2209_IHOLD_IRUN_IHOLD_Pos)
#define TMC2209_IHOLD_IRUN_IRUN_Pos         (8U)
#define TMC2209_IHOLD_IRUN_IRUN_Msk         (0x1FUL << TMC2209_IHOLD_IRUN_IRUN_Pos)
#define TMC2209_IHOLD_IRUN_IHOLD_DELAY_Pos  (16U)
#define TMC2209_IHOLD_IRUN_IHOLD_DELAY_Msk  (0xFUL << TMC2209_IHOLD_IRUN_IHOLD_DELAY_Pos)

/* --- TPOWERDOWN (0x11) --- */
/* No bit fields */

/* --- TSTEP (0x12) --- */
/* No bit fields */

/* --- TPWMTHRS (0x13) --- */
/* No bit fields */

/* --- VACTUAL (0x22) --- */
/* No bit fields */

/* --- TCOOLTHRS (0x14) --- */
/* No bit fields */

/* --- SGTHRS (0x40) --- */
/* No bit fields */

/* --- SG_RESULT (0x41) --- */
/* No bit fields */

/* --- COOLCONF (0x42) --- */
/* Fields not defined */

/* --- MSCNT (0x6A) --- */
/* No bit fields */

/* --- MSCURACT (0x6B) --- */
/* Fields not defined */

/* --- CHOPCONF (0x6C) ---
 * Reset default = 0x10000053
 */
#define TMC2209_CHOPCONF_TOFF_Pos           (0U)
#define TMC2209_CHOPCONF_TOFF_Msk           (0xFUL << TMC2209_CHOPCONF_TOFF_Pos)
#define TMC2209_CHOPCONF_HSTRT_Pos          (4U)
#define TMC2209_CHOPCONF_HSTRT_Msk          (0x7UL << TMC2209_CHOPCONF_HSTRT_Pos)
#define TMC2209_CHOPCONF_HEND_Pos           (7U)
#define TMC2209_CHOPCONF_HEND_Msk           (0xFUL << TMC2209_CHOPCONF_HEND_Pos)
#define TMC2209_CHOPCONF_TBL_Pos            (15U)
#define TMC2209_CHOPCONF_TBL_Msk            (0x3UL << TMC2209_CHOPCONF_TBL_Pos)
#define TMC2209_CHOPCONF_VSENSE_Pos         (17U)
#define TMC2209_CHOPCONF_VSENSE_Msk         (0x1UL << TMC2209_CHOPCONF_VSENSE_Pos)
#define TMC2209_CHOPCONF_MRES_Pos           (24U)
#define TMC2209_CHOPCONF_MRES_Msk           (0xFUL << TMC2209_CHOPCONF_MRES_Pos)
#define TMC2209_CHOPCONF_INTPOL_Pos         (28U)
#define TMC2209_CHOPCONF_INTPOL_Msk         (0x1UL << TMC2209_CHOPCONF_INTPOL_Pos)
#define TMC2209_CHOPCONF_DEDGE_Pos          (29U)
#define TMC2209_CHOPCONF_DEDGE_Msk          (0x1UL << TMC2209_CHOPCONF_DEDGE_Pos)
#define TMC2209_CHOPCONF_DISS2G_Pos         (30U)
#define TMC2209_CHOPCONF_DISS2G_Msk         (0x1UL << TMC2209_CHOPCONF_DISS2G_Pos)
#define TMC2209_CHOPCONF_DISS2VS_Pos        (31U)
#define TMC2209_CHOPCONF_DISS2VS_Msk        (0x1UL << TMC2209_CHOPCONF_DISS2VS_Pos)

/* --- DRV_STATUS (0x6F) --- */
#define TMC2209_DRV_STATUS_OTPW_Pos         (0U)
#define TMC2209_DRV_STATUS_OTPW_Msk         (0x1UL << TMC2209_DRV_STATUS_OTPW_Pos)
#define TMC2209_DRV_STATUS_OT_Pos           (1U)
#define TMC2209_DRV_STATUS_OT_Msk           (0x1UL << TMC2209_DRV_STATUS_OT_Pos)
#define TMC2209_DRV_STATUS_S2GA_Pos         (2U)
#define TMC2209_DRV_STATUS_S2GA_Msk         (0x1UL << TMC2209_DRV_STATUS_S2GA_Pos)
#define TMC2209_DRV_STATUS_S2GB_Pos         (3U)
#define TMC2209_DRV_STATUS_S2GB_Msk         (0x1UL << TMC2209_DRV_STATUS_S2GB_Pos)
#define TMC2209_DRV_STATUS_S2VSA_Pos        (4U)
#define TMC2209_DRV_STATUS_S2VSA_Msk        (0x1UL << TMC2209_DRV_STATUS_S2VSA_Pos)
#define TMC2209_DRV_STATUS_S2VSB_Pos        (5U)
#define TMC2209_DRV_STATUS_S2VSB_Msk        (0x1UL << TMC2209_DRV_STATUS_S2VSB_Pos)
#define TMC2209_DRV_STATUS_OLA_Pos          (6U)
#define TMC2209_DRV_STATUS_OLA_Msk          (0x1UL << TMC2209_DRV_STATUS_OLA_Pos)
#define TMC2209_DRV_STATUS_OLB_Pos          (7U)
#define TMC2209_DRV_STATUS_OLB_Msk          (0x1UL << TMC2209_DRV_STATUS_OLB_Pos)
#define TMC2209_DRV_STATUS_T120_Pos         (8U)
#define TMC2209_DRV_STATUS_T120_Msk         (0x1UL << TMC2209_DRV_STATUS_T120_Pos)
#define TMC2209_DRV_STATUS_T143_Pos         (9U)
#define TMC2209_DRV_STATUS_T143_Msk         (0x1UL << TMC2209_DRV_STATUS_T143_Pos)
#define TMC2209_DRV_STATUS_T150_Pos         (10U)
#define TMC2209_DRV_STATUS_T150_Msk         (0x1UL << TMC2209_DRV_STATUS_T150_Pos)
#define TMC2209_DRV_STATUS_T157_Pos         (11U)
#define TMC2209_DRV_STATUS_T157_Msk         (0x1UL << TMC2209_DRV_STATUS_T157_Pos)
#define TMC2209_DRV_STATUS_CS_ACTUAL_Pos    (16U)
#define TMC2209_DRV_STATUS_CS_ACTUAL_Msk    (0x1FUL << TMC2209_DRV_STATUS_CS_ACTUAL_Pos)
#define TMC2209_DRV_STATUS_STEALTH_Pos      (30U)
#define TMC2209_DRV_STATUS_STEALTH_Msk      (0x1UL << TMC2209_DRV_STATUS_STEALTH_Pos)
#define TMC2209_DRV_STATUS_STST_Pos         (31U)
#define TMC2209_DRV_STATUS_STST_Msk         (0x1UL << TMC2209_DRV_STATUS_STST_Pos)

/* --- PWMCONF (0x70) ---
 * Reset default = 0xC10D0024
 */
/* Fields not defined */

 /* --- PWM_SCALE (0x71) --- */
 /* Fields not defined */

 /* --- PWM_AUTO (0x72) --- */
 /* Fields not defined */

#endif /* TMC2209_REGS_H */

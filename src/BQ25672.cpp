/******************************************************************************
BQ25672.cpp
BQ25672 Arduino / PlatformIO Library

Author: Piotr Malek
Created: 2026
Repository: https://github.com/piotrmalek/BQ25672

This file implements the BQ25672 class for the Texas Instruments BQ25672
battery charger and power-path management IC.

The library provides:
- Full register-level access to the device
- High-level helpers using mV / mA units
- Optional floating-point API
- Optional string helpers for enums, status, and fault decoding

The code is designed to be portable across Arduino-compatible platforms
using the Wire (I2C) interface.

License:
This library is distributed under the MIT License.
See the LICENSE file for details.

Distributed as-is; no warranty is given.
******************************************************************************/

#include "BQ25672.h"

BQ25672::Error BQ25672::begin(bool enable_adc, bool enable_vbus_adc)
{
    uint8_t v;

    // Read PART_INFO register to identify device and revision
    if (!read8(REG::PART_INFO, v))
        return BQ25672::Error::PART_INFO_READ_FAIL;

    // Extract part number (PN) from bits [5:3]
    const uint8_t pn = (v >> 3) & 0x07;

    // Extract silicon revision from bits [2:0]
    const uint8_t rev = v & 0x07;

    // Verify that the connected device is BQ25672
    if (pn != 0b100)
        return BQ25672::Error::WRONG_PART_NUMBER;

    // Verify expected device revision
    if (rev != 0b001)
        return BQ25672::Error::WRONG_DEVICE_REV;

    // Enable ADC subsystem if requested
    if (enable_adc)
    {
        if (!setAdcEnabled(true))
            return BQ25672::Error::ADC_ENABLE_FAIL;
    }

    // Enable VBUS ADC channel if requested
    if (enable_vbus_adc)
    {
        if (!setVbusAdcEnabled(true))
            return BQ25672::Error::VBUS_ADC_ENABLE_FAIL;
    }

    // Initialization completed successfully
    return BQ25672::Error::OK;
}

// --- Configuration / limits ---

// --- MIN_SYS_V (REG 0x00) ---
// Minimum system voltage (VSYSMIN).
// This voltage defines the minimum system rail level that the charger
// will regulate to when the battery is deeply discharged.

bool BQ25672::getMinSystemVoltageRaw(uint8_t &out)
{
    // Read raw MIN_SYS_V register value
    return read8(REG::MIN_SYS_V, out);
}

bool BQ25672::getMinSystemVoltage_mV(uint16_t &mv)
{
    uint8_t reg;

    // Read raw register value
    if (!BQ25672::getMinSystemVoltageRaw(reg))
        return false;

    // Extract VSYSMIN field (bits [5:0])
    const uint8_t code = reg & 0x3F;

    // Convert register code to millivolts
    // VSYSMIN = 2500 mV + code * 250 mV
    mv = uint16_t(2500) + uint16_t(code) * 250;

    // Safety clamp to maximum supported voltage
    if (mv > 16000)
        mv = 16000;

    return true;
}

bool BQ25672::setMinSystemVoltage_mV(uint16_t mv)
{
    // Clamp input value to datasheet-supported range
    if (mv < 2500)
        mv = 2500;
    if (mv > 16000)
        mv = 16000;

    // Convert millivolts to register code
    // code = round((mv - 2500) / 250)
    uint16_t code = (mv - 2500 + 125) / 250; // +125 for nearest-step rounding

    // Limit to 6-bit field width
    if (code > 0x3F)
        code = 0x3F;

    // Update VSYSMIN bits [5:0] in MIN_SYS_V register
    const uint8_t mask = 0x3F; // VSYSMIN[5:0]
    return updateBits(REG::MIN_SYS_V, mask, static_cast<uint8_t>(code));
}

// --- CHG_VLIM (REG 0x01) ---
// Charge voltage regulation limit (VREG).
// VREG[10:0]: 0 mV offset, 10 mV step.
// Effective range: 3000 mV .. 18800 mV (values outside are clamped).

bool BQ25672::getChargeVoltageLimitRaw(uint16_t &out)
{
    // Read raw 16-bit CHG_VLIM register value
    return read16(REG::CHG_VLIM, out);
}

bool BQ25672::getChargeVoltageLimit_mV(uint16_t &mv)
{
    uint16_t raw;

    // Read raw register value
    if (!BQ25672::getChargeVoltageLimitRaw(raw))
        return false;

    // Extract VREG field (bits [10:0])
    const uint16_t code = raw & 0x07FF;

    // Convert register code to millivolts
    // VREG = code * 10 mV
    mv = static_cast<uint16_t>(code * 10);

    // Safety clamp to supported voltage range
    if (mv < 3000)
        mv = 3000;
    if (mv > 18800)
        mv = 18800;

    return true;
}

bool BQ25672::setChargeVoltageLimit_mV(uint16_t mv)
{
    // Clamp input voltage to datasheet-supported range
    if (mv < 3000)
        mv = 3000;
    if (mv > 18800)
        mv = 18800;

    // Convert millivolts to register code
    // 1 LSB = 10 mV, rounded to nearest step
    uint16_t code = (mv + 5) / 10; // +5 for rounding

    // Limit to 11-bit field width
    if (code > 0x07FF)
        code = 0x07FF;

    // Write full 16-bit CHG_VLIM register
    // (no reserved bits below bit 11)
    return write16(REG::CHG_VLIM, code);
}

// --- CHG_ILIM (REG 0x03) ---
// Charge current limit (ICHG).
// ICHG[8:0]: 0 mA offset, 10 mA step.
// Effective range: 50 mA .. 3000 mA (values below are clamped internally).

bool BQ25672::getChargeCurrentLimitRaw(uint16_t &out)
{
    // Read raw 16-bit CHG_ILIM register value
    return read16(REG::CHG_ILIM, out);
}

bool BQ25672::getChargeCurrentLimit_mA(uint16_t &ma)
{
    uint16_t raw;

    // Read raw register value
    if (!getChargeCurrentLimitRaw(raw))
        return false;

    // Extract ICHG field (bits [8:0])
    const uint16_t code = raw & 0x01FF;

    // Convert register code to milliamps
    // ICHG = code * 10 mA
    ma = static_cast<uint16_t>(code * 10);

    // Safety clamp to datasheet-defined limits
    if (ma < 50)
        ma = 50;   // datasheet: clamped low
    if (ma > 3000)
        ma = 3000; // datasheet maximum

    return true;
}

bool BQ25672::setChargeCurrentLimit_mA(uint16_t ma)
{
    // Clamp input current to datasheet-supported range
    if (ma < 50)
        ma = 50;
    if (ma > 3000)
        ma = 3000;

    // Convert milliamps to register code
    // 1 LSB = 10 mA, rounded to nearest step
    uint16_t code = (ma + 5) / 10;

    // Limit to 9-bit field width
    if (code > 0x01FF)
        code = 0x01FF;

    // Write full 16-bit CHG_ILIM register
    // (bits [15:9] are reserved or read-only)
    return write16(REG::CHG_ILIM, code);
}

// --- IN_VLIM (REG 0x05) ---
// Input voltage limit (VINDPM).
// VINDPM[7:0]: 0 mV offset, 100 mV step.
// Effective range: 3600 mV .. 22000 mV (values below are clamped internally).
// NOTE: This register is NOT reset by REG_RST or watchdog reset and
//       may be automatically updated on adapter plug/unplug events.

bool BQ25672::getInputVoltageLimitRaw(uint8_t &out)
{
    // Read raw IN_VLIM register value
    return read8(REG::IN_VLIM, out);
}

bool BQ25672::getInputVoltageLimit_mV(uint16_t &mv)
{
    uint8_t reg;

    // Read raw register value
    if (!getInputVoltageLimitRaw(reg))
        return false;

    // Convert register code to millivolts
    // VINDPM = code * 100 mV
    mv = static_cast<uint16_t>(reg) * 100u;

    // Safety clamp to datasheet-defined limits
    if (mv < 3600)
        mv = 3600;   // datasheet: clamped low
    if (mv > 22000)
        mv = 22000;  // datasheet maximum

    return true;
}

bool BQ25672::setInputVoltageLimit_mV(uint16_t mv)
{
    // Clamp input voltage to datasheet-supported range
    if (mv < 3600)
        mv = 3600;
    if (mv > 22000)
        mv = 22000;

    // Convert millivolts to register code
    // 1 LSB = 100 mV, rounded to nearest step
    uint16_t code = (mv + 50) / 100;

    // Limit to 8-bit register width
    if (code > 0xFF)
        code = 0xFF;

    // Write IN_VLIM register
    return write8(REG::IN_VLIM, static_cast<uint8_t>(code));
}

// --- IN_ILIM (REG 0x06) ---
// Input current limit (IINDPM).
// IINDPM[8:0]: 0 mA offset, 10 mA step.
// Effective range: 100 mA .. 3300 mA (values below are clamped internally).

bool BQ25672::getInputCurrentLimitRaw(uint16_t &out)
{
    // Read raw 16-bit IN_ILIM register value
    return read16(REG::IN_ILIM, out);
}

bool BQ25672::getInputCurrentLimit_mA(uint16_t &ma)
{
    uint16_t raw;

    // Read raw register value
    if (!getInputCurrentLimitRaw(raw))
        return false;

    // Extract IINDPM field (bits [8:0])
    const uint16_t code = raw & 0x01FF;

    // Convert register code to milliamps
    // IINDPM = code * 10 mA
    ma = static_cast<uint16_t>(code * 10);

    // Safety clamp to datasheet-defined limits
    if (ma < 100)
        ma = 100;   // datasheet: clamped low
    if (ma > 3300)
        ma = 3300;  // datasheet maximum

    return true;
}

bool BQ25672::setInputCurrentLimit_mA(uint16_t ma)
{
    // Clamp input current to datasheet-supported range
    if (ma < 100)
        ma = 100;
    if (ma > 3300)
        ma = 3300;

    // Convert milliamps to register code
    // 1 LSB = 10 mA, rounded to nearest step
    uint16_t code = (ma + 5) / 10;

    // Limit to 9-bit field width
    if (code > 0x01FF)
        code = 0x01FF;

    // Write full 16-bit IN_ILIM register
    return write16(REG::IN_ILIM, code);
}

// --- PRECHG_CTRL (REG 0x08) ---
// Precharge control configuration.
// [7:6] VBAT_LOWV[1:0] - Battery voltage threshold for transition
//                       from precharge to fast charge, expressed
//                       as a ratio of the programmed VREG.
// [5:0] IPRECHG[5:0]  - Precharge current limit.
//                       40 mA step, effective range: 40 mA .. 2000 mA
//                       (values below are clamped internally).

bool BQ25672::getPrechargeControlRaw(uint8_t &out)
{
    // Read raw PRECHG_CTRL register value
    return read8(REG::PRECHG_CTRL, out);
}

bool BQ25672::getPrechargeVbatThreshold(PrechargeVbatThreshold &thr)
{
    uint8_t reg;

    // Read raw register value
    if (!getPrechargeControlRaw(reg))
        return false;

    // Extract VBAT_LOWV field (bits [7:6])
    thr = static_cast<PrechargeVbatThreshold>((reg >> 6) & 0x03);

    return true;
}

bool BQ25672::setPrechargeVbatThreshold(PrechargeVbatThreshold thr)
{
    // Update VBAT_LOWV field (bits [7:6])
    const uint8_t mask = 0b11000000;
    const uint8_t val  = (static_cast<uint8_t>(thr) & 0x03) << 6;

    return updateBits(REG::PRECHG_CTRL, mask, val);
}

bool BQ25672::getPrechargeCurrentLimit_mA(uint16_t &ma)
{
    uint8_t reg;

    // Read raw PRECHG_CTRL register value
    if (!read8(REG::PRECHG_CTRL, reg))
        return false;

    // Extract IPRECHG field (bits [5:0])
    const uint8_t code = reg & 0x3F;

    // Convert register code to milliamps
    // IPRECHG = code * 40 mA
    ma = uint16_t(code) * 40;

    // Safety clamp to datasheet-defined limits
    if (ma < 40)
        ma = 40;    // clamped low
    if (ma > 2000)
        ma = 2000;  // datasheet maximum

    return true;
}

bool BQ25672::setPrechargeCurrentLimit_mA(uint16_t ma)
{
    // Clamp input current to datasheet-supported range
    if (ma < 40)
        ma = 40;
    if (ma > 2000)
        ma = 2000;

    // Convert milliamps to register code
    // 1 LSB = 40 mA, rounded to nearest step
    uint16_t code = (ma + 20) / 40; // +20 for rounding

    // Limit to 6-bit field width
    if (code > 0x3F)
        code = 0x3F;

    // Update IPRECHG field (bits [5:0])
    const uint8_t mask = 0x3F;
    return updateBits(REG::PRECHG_CTRL, mask, static_cast<uint8_t>(code));
}

// --- TERM_CTRL (REG 0x09) ---
// Charge termination and reset control.
// [6]   REG_RST     - Register reset and watchdog timer reset.
//                     Writing '1' resets registers to default values.
//                     This bit is typically self-clearing.
// [5]   STOP_WD_CHG - When set, watchdog expiration disables charging
//                     by forcing EN_CHG = 0.
// [4:0] ITERM[4:0]  - Termination current threshold.
//                     40 mA step, effective range: 40 mA .. 1000 mA
//                     (values below are clamped internally).

bool BQ25672::getTerminationControlRaw(uint8_t &out)
{
    // Read raw TERM_CTRL register value
    return read8(REG::TERM_CTRL, out);
}

// --- Bit 6: REG_RST ---

bool BQ25672::getRegResetBit(bool &enabled)
{
    uint8_t reg;

    // Read current TERM_CTRL register state
    if (!getTerminationControlRaw(reg))
        return false;

    // Extract REG_RST bit
    enabled = (reg & (1u << 6)) != 0;
    return true;
}

// Trigger a register reset by writing '1' to REG_RST bit.
// NOTE: According to the datasheet, this bit is self-clearing.
bool BQ25672::triggerRegisterReset()
{
    const uint8_t mask = (1u << 6);

    // Write '1' to REG_RST to initiate register and timer reset
    return updateBits(REG::TERM_CTRL, mask, mask);
}

// --- Bit 5: STOP_WD_CHG ---

bool BQ25672::getStopWatchdogCharge(bool &enabled)
{
    uint8_t reg;

    // Read current TERM_CTRL register state
    if (!getTerminationControlRaw(reg))
        return false;

    // Extract STOP_WD_CHG bit
    enabled = (reg & (1u << 5)) != 0;
    return true;
}

bool BQ25672::setStopWatchdogCharge(bool enable)
{
    // Update STOP_WD_CHG bit (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::TERM_CTRL, mask, enable ? mask : 0);
}

// --- Bits 4:0: ITERM ---

bool BQ25672::getTerminationCurrent_mA(uint16_t &ma)
{
    uint8_t reg;

    // Read raw TERM_CTRL register value
    if (!getTerminationControlRaw(reg))
        return false;

    // Extract ITERM field (bits [4:0])
    const uint8_t code = reg & 0x1F;

    // Convert register code to milliamps
    // ITERM = code * 40 mA
    ma = uint16_t(code) * 40;

    // Safety clamp to datasheet-defined limits
    if (ma < 40)
        ma = 40;     // clamped low
    if (ma > 1000)
        ma = 1000;   // datasheet maximum

    return true;
}

bool BQ25672::setTerminationCurrent_mA(uint16_t ma)
{
    // Clamp input current to datasheet-supported range
    if (ma < 40)
        ma = 40;
    if (ma > 1000)
        ma = 1000;

    // Convert milliamps to register code
    // 1 LSB = 40 mA, rounded to nearest step
    uint16_t code = (ma + 20) / 40;

    // Limit to 5-bit field width
    if (code > 0x1F)
        code = 0x1F;

    // Update ITERM field (bits [4:0])
    const uint8_t mask = 0x1F;
    return updateBits(REG::TERM_CTRL, mask, static_cast<uint8_t>(code));
}

// --- RECHG_CTRL (REG 0x0A) ---
// Recharge control configuration.
// [7:6] CELL[1:0]   - Battery cell count configuration (1S .. 4S).
// [5:4] TRECHG[1:0] - Recharge deglitch time selection.
// [3:0] VRECHG[3:0] - Recharge voltage threshold offset below VREG.
//                     Offset: 50 mV, step: 50 mV.
//                     Effective range: 50 mV .. 800 mV.

bool BQ25672::getRechargeControlRaw(uint8_t &out)
{
    // Read raw RECHG_CTRL register value
    return read8(REG::RECHG_CTRL, out);
}

// --- Bits 7:6: CELL (battery cell count) ---

bool BQ25672::getCellCount(CellCount &cells)
{
    uint8_t reg;

    // Read current RECHG_CTRL register state
    if (!getRechargeControlRaw(reg))
        return false;

    // Extract CELL field (bits [7:6])
    cells = static_cast<CellCount>((reg >> 6) & 0x03);
    return true;
}

bool BQ25672::setCellCount(CellCount cells)
{
    // Update CELL field (bits [7:6])
    const uint8_t mask = 0b11000000;
    const uint8_t val  = (static_cast<uint8_t>(cells) & 0x03) << 6;

    return updateBits(REG::RECHG_CTRL, mask, val);
}

// --- Bits 5:4: TRECHG (recharge deglitch time) ---

bool BQ25672::getRechargeDeglitch(RechargeDeglitch &t)
{
    uint8_t reg;

    // Read current RECHG_CTRL register state
    if (!getRechargeControlRaw(reg))
        return false;

    // Extract TRECHG field (bits [5:4])
    t = static_cast<RechargeDeglitch>((reg >> 4) & 0x03);
    return true;
}

bool BQ25672::setRechargeDeglitch(RechargeDeglitch t)
{
    // Update TRECHG field (bits [5:4])
    const uint8_t mask = 0b00110000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 4;

    return updateBits(REG::RECHG_CTRL, mask, val);
}

// --- Bits 3:0: VRECHG (recharge threshold offset below VREG) ---

bool BQ25672::getRechargeThresholdOffset_mV(uint16_t &mv)
{
    uint8_t reg;

    // Read current RECHG_CTRL register state
    if (!getRechargeControlRaw(reg))
        return false;

    // Extract VRECHG field (bits [3:0])
    const uint8_t code = reg & 0x0F;

    // Convert register code to millivolts
    // VRECHG = 50 mV + code * 50 mV
    mv = uint16_t(50) + uint16_t(code) * 50;

    // Safety clamp to datasheet-defined limits
    if (mv < 50)
        mv = 50;
    if (mv > 800)
        mv = 800;

    return true;
}

bool BQ25672::setRechargeThresholdOffset_mV(uint16_t mv)
{
    // Clamp input offset to datasheet-supported range
    if (mv < 50)
        mv = 50;
    if (mv > 800)
        mv = 800;

    // Convert millivolts to register code
    // code = round((mv - 50) / 50)
    uint16_t code = (mv - 50 + 25) / 50; // +25 for nearest-step rounding

    // Limit to 4-bit field width
    if (code > 0x0F)
        code = 0x0F;

    // Update VRECHG field (bits [3:0])
    const uint8_t mask = 0x0F;
    return updateBits(REG::RECHG_CTRL, mask, static_cast<uint8_t>(code));
}

// --- VOTG (REG 0x0B) ---
// OTG output voltage configuration.
// VOTG[10:0]: 2800 mV offset, 10 mV step.
// Effective range: 2800 mV .. 22000 mV (values above are clamped internally).

bool BQ25672::getOtgVoltageRaw(uint16_t &out)
{
    // Read raw 16-bit VOTG register value
    return read16(REG::VOTG, out);
}

bool BQ25672::getOtgVoltage_mV(uint16_t &mv)
{
    uint16_t raw;

    // Read raw register value
    if (!getOtgVoltageRaw(raw))
        return false;

    // Extract VOTG field (bits [10:0])
    const uint16_t code = raw & 0x07FF;

    // Convert register code to millivolts
    // VOTG = 2800 mV + code * 10 mV
    mv = uint16_t(2800) + code * 10;

    // Safety clamp to datasheet-defined limits
    if (mv < 2800)
        mv = 2800;
    if (mv > 22000)
        mv = 22000;

    return true;
}

bool BQ25672::setOtgVoltage_mV(uint16_t mv)
{
    // Clamp input voltage to datasheet-supported range
    if (mv < 2800)
        mv = 2800;
    if (mv > 22000)
        mv = 22000;

    // Convert millivolts to register code
    // code = round((mv - 2800) / 10)
    uint16_t code = (mv - 2800 + 5) / 10; // +5 for nearest-step rounding

    // Limit to 11-bit field width
    if (code > 0x07FF)
        code = 0x07FF;

    // Write full 16-bit VOTG register
    return write16(REG::VOTG, code);
}

// --- IOTG (REG 0x0D) ---
// OTG current and precharge safety timer control.
// [7]   PRECHG_TMR - Precharge safety timer selection
//                   0: 2 hours
//                   1: 0.5 hours
// [6:0] IOTG[6:0]  - OTG output current limit.
//                   40 mA step, effective range: 160 mA .. 3360 mA
//                   (values below are clamped internally).

bool BQ25672::getIotgControlRaw(uint8_t &out)
{
    // Read raw IOTG register value
    return read8(REG::IOTG, out);
}

// --- Bit 7: PRECHG_TMR ---

bool BQ25672::getPrechargeSafetyTimer(PrechargeSafetyTimer &t)
{
    uint8_t reg;

    // Read current IOTG register state
    if (!getIotgControlRaw(reg))
        return false;

    // Decode PRECHG_TMR bit
    t = ((reg & (1u << 7)) != 0)
            ? PrechargeSafetyTimer::HRS_0_5
            : PrechargeSafetyTimer::HRS_2;

    return true;
}

bool BQ25672::setPrechargeSafetyTimer(PrechargeSafetyTimer t)
{
    // Update PRECHG_TMR bit (bit 7)
    const uint8_t mask = (1u << 7);
    const uint8_t val  = (t == PrechargeSafetyTimer::HRS_0_5) ? mask : 0;

    return updateBits(REG::IOTG, mask, val);
}

// --- Bits 6:0: IOTG (OTG current limit) ---

bool BQ25672::getOtgCurrentLimit_mA(uint16_t &ma)
{
    uint8_t reg;

    // Read current IOTG register state
    if (!getIotgControlRaw(reg))
        return false;

    // Extract IOTG field (bits [6:0])
    const uint8_t code = reg & 0x7F;

    // Convert register code to milliamps
    // IOTG = code * 40 mA
    ma = uint16_t(code) * 40;

    // Safety clamp to datasheet-defined limits
    if (ma < 160)
        ma = 160;   // clamped low / minimum supported value
    if (ma > 3360)
        ma = 3360;  // datasheet maximum

    return true;
}

bool BQ25672::setOtgCurrentLimit_mA(uint16_t ma)
{
    // Clamp input current to datasheet-supported range
    if (ma < 160)
        ma = 160;
    if (ma > 3360)
        ma = 3360;

    // Convert milliamps to register code
    // 1 LSB = 40 mA, rounded to nearest step
    uint16_t code = (ma + 20) / 40;

    // Limit to 7-bit field width
    if (code > 0x7F)
        code = 0x7F;

    // Update IOTG field (bits [6:0])
    const uint8_t mask = 0x7F;
    return updateBits(REG::IOTG, mask, static_cast<uint8_t>(code));
}

// --- TIMER_CTRL (REG 0x0E) ---
// Charge timer configuration and behavior under regulation conditions.
// [7:6] TOPOFF_TMR[1:0] - Top-off timer setting (controls top-off duration).
// [5]   EN_TRICHG_TMR   - Enable trickle charge timer (fixed 1 hour when enabled).
// [4]   EN_PRECHG_TMR   - Enable precharge safety timer.
// [3]   EN_CHG_TMR      - Enable fast charge safety timer.
// [2:1] CHG_TMR[1:0]    - Fast charge timer duration selection.
// [0]   TMR2X_EN        - Slow timers by 2x during input DPM or thermal regulation
//                         (extends safety timers when regulation limits charging).

bool BQ25672::getTimerControlRaw(uint8_t &out)
{
    // Read raw TIMER_CTRL register value
    return read8(REG::TIMER_CTRL, out);
}

// --- Bits 7:6: TOPOFF_TMR ---

bool BQ25672::getTopOffTimer(TopOffTimer &t)
{
    uint8_t reg;

    // Read current TIMER_CTRL register state
    if (!getTimerControlRaw(reg))
        return false;

    // Extract TOPOFF_TMR field (bits [7:6])
    t = static_cast<TopOffTimer>((reg >> 6) & 0x03);
    return true;
}

bool BQ25672::setTopOffTimer(TopOffTimer t)
{
    // Update TOPOFF_TMR field (bits [7:6])
    const uint8_t mask = 0b11000000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 6;

    return updateBits(REG::TIMER_CTRL, mask, val);
}

// --- Bit 5: EN_TRICHG_TMR (trickle charge timer enable) ---

bool BQ25672::getTrickleChargeTimerEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TIMER_CTRL register state
    if (!getTimerControlRaw(reg))
        return false;

    // Extract EN_TRICHG_TMR bit
    enabled = (reg & (1u << 5)) != 0;
    return true;
}

bool BQ25672::setTrickleChargeTimerEnabled(bool enable)
{
    // Update EN_TRICHG_TMR bit (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::TIMER_CTRL, mask, enable ? mask : 0);
}

// --- Bit 4: EN_PRECHG_TMR (precharge safety timer enable) ---

bool BQ25672::getPrechargeTimerEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TIMER_CTRL register state
    if (!getTimerControlRaw(reg))
        return false;

    // Extract EN_PRECHG_TMR bit
    enabled = (reg & (1u << 4)) != 0;
    return true;
}

bool BQ25672::setPrechargeTimerEnabled(bool enable)
{
    // Update EN_PRECHG_TMR bit (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::TIMER_CTRL, mask, enable ? mask : 0);
}

// --- Bit 3: EN_CHG_TMR (fast charge safety timer enable) ---

bool BQ25672::getFastChargeTimerEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TIMER_CTRL register state
    if (!getTimerControlRaw(reg))
        return false;

    // Extract EN_CHG_TMR bit
    enabled = (reg & (1u << 3)) != 0;
    return true;
}

bool BQ25672::setFastChargeTimerEnabled(bool enable)
{
    // Update EN_CHG_TMR bit (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::TIMER_CTRL, mask, enable ? mask : 0);
}

// --- Bits 2:1: CHG_TMR (fast charge timer duration) ---

bool BQ25672::getFastChargeTimer(FastChargeTimer &t)
{
    uint8_t reg;

    // Read current TIMER_CTRL register state
    if (!getTimerControlRaw(reg))
        return false;

    // Extract CHG_TMR field (bits [2:1])
    t = static_cast<FastChargeTimer>((reg >> 1) & 0x03);
    return true;
}

bool BQ25672::setFastChargeTimer(FastChargeTimer t)
{
    // Update CHG_TMR field (bits [2:1])
    const uint8_t mask = 0b00000110;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 1;

    return updateBits(REG::TIMER_CTRL, mask, val);
}

// --- Bit 0: TMR2X_EN (timer slow-down during regulation) ---

bool BQ25672::getTimer2xEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TIMER_CTRL register state
    if (!getTimerControlRaw(reg))
        return false;

    // Extract TMR2X_EN bit
    enabled = (reg & 0x01) != 0;
    return true;
}

bool BQ25672::setTimer2xEnabled(bool enable)
{
    // Update TMR2X_EN bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::TIMER_CTRL, mask, enable ? mask : 0);
}

// --- Charger control ---

// --- CHG_CTRL0 (REG 0x0F) ---
// Main charger control register.
// [7] EN_AUTO_IBATDIS - Enable automatic battery discharge during BAT OVP fault.
// [6] FORCE_IBATDIS   - Force battery discharge current regardless of fault state.
// [5] EN_CHG          - Master charger enable.
// [4] EN_ICO          - Enable Input Current Optimizer (ICO).
// [3] FORCE_ICO       - Force start of ICO measurement.
//                       Valid only when EN_ICO = 1. Bit is self-clearing.
// [2] EN_HIZ          - Enable High-Impedance (HIZ) mode.
//                       Automatically cleared when an adapter is plugged in.
// [1] EN_TERM         - Enable charge termination.
// [0] Reserved / not used (preserved).

bool BQ25672::getChargerControl0Raw(uint8_t &out)
{
    // Read raw CHG_CTRL0 register value
    return read8(REG::CHG_CTRL0, out);
}

// --- Bit 7: EN_AUTO_IBATDIS ---

bool BQ25672::getAutoIbatDischargeEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL0 register state
    if (!getChargerControl0Raw(reg))
        return false;

    // Extract EN_AUTO_IBATDIS bit
    enabled = (reg & (1u << 7)) != 0;
    return true;
}

bool BQ25672::setAutoIbatDischargeEnabled(bool enable)
{
    // Update EN_AUTO_IBATDIS bit (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::CHG_CTRL0, mask, enable ? mask : 0);
}

// --- Bit 6: FORCE_IBATDIS ---

bool BQ25672::getForceIbatDischarge(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL0 register state
    if (!getChargerControl0Raw(reg))
        return false;

    // Extract FORCE_IBATDIS bit
    enabled = (reg & (1u << 6)) != 0;
    return true;
}

bool BQ25672::setForceIbatDischarge(bool enable)
{
    // Update FORCE_IBATDIS bit (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::CHG_CTRL0, mask, enable ? mask : 0);
}

// --- Bit 5: EN_CHG (charger enable) ---

bool BQ25672::getChargeEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL0 register state
    if (!getChargerControl0Raw(reg))
        return false;

    // Extract EN_CHG bit
    enabled = (reg & (1u << 5)) != 0;
    return true;
}

bool BQ25672::setChargeEnabled(bool enable)
{
    // Update EN_CHG bit (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::CHG_CTRL0, mask, enable ? mask : 0);
}

// --- Bit 4: EN_ICO (Input Current Optimizer enable) ---

bool BQ25672::getIcoEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL0 register state
    if (!getChargerControl0Raw(reg))
        return false;

    // Extract EN_ICO bit
    enabled = (reg & (1u << 4)) != 0;
    return true;
}

bool BQ25672::setIcoEnabled(bool enable)
{
    // Update EN_ICO bit (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::CHG_CTRL0, mask, enable ? mask : 0);
}

// --- Bit 3: FORCE_ICO ---

// Force start of ICO measurement.
// NOTE: This bit is self-clearing and only valid when EN_ICO is enabled.
bool BQ25672::triggerIcoStart()
{
    const uint8_t mask = (1u << 3);

    // Write '1' to FORCE_ICO to initiate ICO
    return updateBits(REG::CHG_CTRL0, mask, mask);
}

// Safe wrapper: start ICO only if ICO is enabled
bool BQ25672::triggerIcoStartSafe()
{
    bool en;

    // Verify that ICO is enabled before forcing start
    if (!getIcoEnabled(en))
        return false;
    if (!en)
        return false;

    return triggerIcoStart();
}

// --- Bit 2: EN_HIZ (High-Impedance mode) ---

bool BQ25672::getHizEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL0 register state
    if (!getChargerControl0Raw(reg))
        return false;

    // Extract EN_HIZ bit
    enabled = (reg & (1u << 2)) != 0;
    return true;
}

bool BQ25672::setHizEnabled(bool enable)
{
    // Update EN_HIZ bit (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::CHG_CTRL0, mask, enable ? mask : 0);
}

// --- Bit 1: EN_TERM (charge termination enable) ---

bool BQ25672::getTerminationEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL0 register state
    if (!getChargerControl0Raw(reg))
        return false;

    // Extract EN_TERM bit
    enabled = (reg & (1u << 1)) != 0;
    return true;
}

bool BQ25672::setTerminationEnabled(bool enable)
{
    // Update EN_TERM bit (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::CHG_CTRL0, mask, enable ? mask : 0);
}

// --- CHG_CTRL1 (REG 0x10) ---
// Charger control and watchdog configuration.
// [5:4] VAC_OVP[1:0]  - AC input over-voltage protection (OVP) threshold selection.
// [3]   WD_RST        - I2C watchdog timer reset trigger.
//                       Writing '1' resets the watchdog timer.
//                       This bit is self-clearing.
// [2:0] WATCHDOG[2:0] - Watchdog timer configuration.
// [7:6] Reserved      - Reserved bits (preserved).

bool BQ25672::getChargerControl1Raw(uint8_t &out)
{
    // Read raw CHG_CTRL1 register value
    return read8(REG::CHG_CTRL1, out);
}

// --- Bits 5:4: VAC_OVP (input over-voltage threshold) ---

bool BQ25672::getVacOvpThreshold(VacOvpThreshold &t)
{
    uint8_t reg;

    // Read current CHG_CTRL1 register state
    if (!getChargerControl1Raw(reg))
        return false;

    // Extract VAC_OVP field (bits [5:4])
    t = static_cast<VacOvpThreshold>((reg >> 4) & 0x03);
    return true;
}

bool BQ25672::setVacOvpThreshold(VacOvpThreshold t)
{
    // Update VAC_OVP field (bits [5:4])
    const uint8_t mask = 0b00110000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 4;

    return updateBits(REG::CHG_CTRL1, mask, val);
}

// --- Bit 3: WD_RST (watchdog reset trigger) ---

// Reset the I2C watchdog timer.
// NOTE: Writing '1' resets the watchdog; the bit auto-clears afterward.
bool BQ25672::triggerWatchdogReset()
{
    const uint8_t mask = (1u << 3);

    // Write '1' to WD_RST to reset watchdog timer
    return updateBits(REG::CHG_CTRL1, mask, mask);
}

// --- Bits 2:0: WATCHDOG (watchdog timer configuration) ---

bool BQ25672::getWatchdogTimer(WatchdogTimer &t)
{
    uint8_t reg;

    // Read current CHG_CTRL1 register state
    if (!getChargerControl1Raw(reg))
        return false;

    // Extract WATCHDOG field (bits [2:0])
    t = static_cast<WatchdogTimer>(reg & 0x07);
    return true;
}

bool BQ25672::setWatchdogTimer(WatchdogTimer t)
{
    // Update WATCHDOG field (bits [2:0])
    const uint8_t mask = 0x07;
    return updateBits(REG::CHG_CTRL1, mask, static_cast<uint8_t>(t) & 0x07);
}

// --- CHG_CTRL2 (REG 0x11) ---
// Charger control: D+/D- detection, HVDCP, and ship-FET (SDRV) control.
// [7]   FORCE_INDET    - Force D+/D- detection (write '1' to trigger, self-clearing).
// [6]   AUTO_INDET_EN  - Enable automatic D+/D- detection on VBUS plug-in.
// [5]   EN_12V         - Enable 12V mode advertisement/selection for HVDCP.
// [4]   EN_9V          - Enable 9V mode advertisement/selection for HVDCP.
// [3]   HVDCP_EN       - Enable HVDCP (High Voltage Dedicated Charging Port) handshake.
// [2:1] SDRV_CTRL[1:0] - Ship-FET (SFET) / SDRV control mode selection.
// [0]   SDRV_DLY       - Delay behavior for SDRV_CTRL action
//                       0: add ~10 s delay before applying SDRV_CTRL
//                       1: no delay

bool BQ25672::getChargerControl2Raw(uint8_t &out)
{
    // Read raw CHG_CTRL2 register value
    return read8(REG::CHG_CTRL2, out);
}

// --- Bit 7: FORCE_INDET (manual D+/D- detection trigger) ---

// Force a D+/D- detection cycle.
// NOTE: Writing '1' triggers detection and the bit auto-clears afterward.
bool BQ25672::triggerDpDmDetection()
{
    const uint8_t mask = (1u << 7);
    return updateBits(REG::CHG_CTRL2, mask, mask);
}

// --- Bit 6: AUTO_INDET_EN (automatic D+/D- detection enable) ---

bool BQ25672::getAutoDpDmDetectionEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL2 register state
    if (!getChargerControl2Raw(reg))
        return false;

    // Extract AUTO_INDET_EN bit
    enabled = (reg & (1u << 6)) != 0;
    return true;
}

bool BQ25672::setAutoDpDmDetectionEnabled(bool enable)
{
    // Update AUTO_INDET_EN bit (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::CHG_CTRL2, mask, enable ? mask : 0);
}

// --- Bit 5: EN_12V (HVDCP 12V enable) ---

bool BQ25672::getHvdcp12VEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL2 register state
    if (!getChargerControl2Raw(reg))
        return false;

    // Extract EN_12V bit
    enabled = (reg & (1u << 5)) != 0;
    return true;
}

bool BQ25672::setHvdcp12VEnabled(bool enable)
{
    // Update EN_12V bit (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::CHG_CTRL2, mask, enable ? mask : 0);
}

// --- Bit 4: EN_9V (HVDCP 9V enable) ---

bool BQ25672::getHvdcp9VEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL2 register state
    if (!getChargerControl2Raw(reg))
        return false;

    // Extract EN_9V bit
    enabled = (reg & (1u << 4)) != 0;
    return true;
}

bool BQ25672::setHvdcp9VEnabled(bool enable)
{
    // Update EN_9V bit (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::CHG_CTRL2, mask, enable ? mask : 0);
}

// --- Bit 3: HVDCP_EN (HVDCP handshake enable) ---

bool BQ25672::getHvdcpEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL2 register state
    if (!getChargerControl2Raw(reg))
        return false;

    // Extract HVDCP_EN bit
    enabled = (reg & (1u << 3)) != 0;
    return true;
}

bool BQ25672::setHvdcpEnabled(bool enable)
{
    // Update HVDCP_EN bit (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::CHG_CTRL2, mask, enable ? mask : 0);
}

// --- Bits 2:1: SDRV_CTRL (ship-FET / SDRV control) ---

bool BQ25672::getSdrvControl(SdrvCtrl &mode)
{
    uint8_t reg;

    // Read current CHG_CTRL2 register state
    if (!getChargerControl2Raw(reg))
        return false;

    // Extract SDRV_CTRL field (bits [2:1])
    mode = static_cast<SdrvCtrl>((reg >> 1) & 0x03);
    return true;
}

bool BQ25672::setSdrvControl(SdrvCtrl mode)
{
    // Update SDRV_CTRL field (bits [2:1])
    const uint8_t mask = 0b00000110;
    const uint8_t val  = (static_cast<uint8_t>(mode) & 0x03) << 1;
    return updateBits(REG::CHG_CTRL2, mask, val);
}

// --- Bit 0: SDRV_DLY (delay control for SDRV action) ---

bool BQ25672::getSdrvDelayNo10s(bool &no_delay)
{
    uint8_t reg;

    // Read current CHG_CTRL2 register state
    if (!getChargerControl2Raw(reg))
        return false;

    // Extract SDRV_DLY bit
    no_delay = (reg & 0x01) != 0;
    return true;
}

// true  = do NOT add ~10 s delay before applying SDRV_CTRL action
// false = add ~10 s delay before applying SDRV_CTRL action
bool BQ25672::setSdrvDelayNo10s(bool no_delay)
{
    // Update SDRV_DLY bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::CHG_CTRL2, mask, no_delay ? mask : 0);
}

// --- CHG_CTRL3 (REG 0x12) ---
// Charger control: ACDRV, OTG, PFM behavior, ship-mode wake-up, and OOA control.
// [7] DIS_ACDRV    - Disable both ACDRV1 and ACDRV2 drivers when set.
// [6] EN_OTG       - Enable OTG (boost) mode.
// [5] PFM_OTG_DIS  - Disable PFM in OTG mode
//                    0: PFM enabled, 1: PFM disabled.
// [4] PFM_FWD_DIS  - Disable PFM in forward (buck) mode
//                    0: PFM enabled, 1: PFM disabled.
// [3] WKUP_DLY     - Ship mode wake-up delay selection
//                    0: 1 s delay (default)
//                    1: 15 ms delay.
// [2] DIS_LDO      - Disable BATFET LDO mode during precharge
//                    0: LDO enabled, 1: LDO disabled.
// [1] DIS_OTG_OOA  - Disable OOA (Out-Of-Audio / Out-Of-Adapter) protection in OTG mode
//                    0: OOA enabled, 1: OOA disabled.
// [0] DIS_FWD_OOA  - Disable OOA protection in forward (buck) mode
//                    0: OOA enabled, 1: OOA disabled.

bool BQ25672::getChargerControl3Raw(uint8_t &out)
{
    // Read raw CHG_CTRL3 register value
    return read8(REG::CHG_CTRL3, out);
}

// --- Bit 7: DIS_ACDRV ---

bool BQ25672::getAcdrvDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract DIS_ACDRV bit
    disabled = (reg & (1u << 7)) != 0;
    return true;
}

bool BQ25672::setAcdrvDisabled(bool disable)
{
    // Update DIS_ACDRV bit (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::CHG_CTRL3, mask, disable ? mask : 0);
}

// --- Bit 6: EN_OTG ---

bool BQ25672::getOtgEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract EN_OTG bit
    enabled = (reg & (1u << 6)) != 0;
    return true;
}

bool BQ25672::setOtgEnabled(bool enable)
{
    // Update EN_OTG bit (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::CHG_CTRL3, mask, enable ? mask : 0);
}

// --- Bit 5: PFM_OTG_DIS ---

bool BQ25672::getPfmOtgDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract PFM_OTG_DIS bit
    disabled = (reg & (1u << 5)) != 0;
    return true;
}

bool BQ25672::setPfmOtgDisabled(bool disable)
{
    // Update PFM_OTG_DIS bit (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::CHG_CTRL3, mask, disable ? mask : 0);
}

// --- Bit 4: PFM_FWD_DIS ---

bool BQ25672::getPfmForwardDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract PFM_FWD_DIS bit
    disabled = (reg & (1u << 4)) != 0;
    return true;
}

bool BQ25672::setPfmForwardDisabled(bool disable)
{
    // Update PFM_FWD_DIS bit (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::CHG_CTRL3, mask, disable ? mask : 0);
}

// --- Bit 3: WKUP_DLY (ship-mode wake-up delay) ---

bool BQ25672::getWakeupDelay15ms(bool &is_15ms)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract WKUP_DLY bit
    is_15ms = (reg & (1u << 3)) != 0;
    return true;
}

bool BQ25672::setWakeupDelay15ms(bool is_15ms)
{
    // Update WKUP_DLY bit (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::CHG_CTRL3, mask, is_15ms ? mask : 0);
}

// --- Bit 2: DIS_LDO (BATFET LDO disable) ---

bool BQ25672::getBatfetLdoDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract DIS_LDO bit
    disabled = (reg & (1u << 2)) != 0;
    return true;
}

bool BQ25672::setBatfetLdoDisabled(bool disable)
{
    // Update DIS_LDO bit (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::CHG_CTRL3, mask, disable ? mask : 0);
}

// --- Bit 1: DIS_OTG_OOA ---

bool BQ25672::getOoaOtgDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract DIS_OTG_OOA bit
    disabled = (reg & (1u << 1)) != 0;
    return true;
}

bool BQ25672::setOoaOtgDisabled(bool disable)
{
    // Update DIS_OTG_OOA bit (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::CHG_CTRL3, mask, disable ? mask : 0);
}

// --- Bit 0: DIS_FWD_OOA ---

bool BQ25672::getOoaForwardDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL3 register state
    if (!getChargerControl3Raw(reg))
        return false;

    // Extract DIS_FWD_OOA bit
    disabled = (reg & 0x01) != 0;
    return true;
}

bool BQ25672::setOoaForwardDisabled(bool disable)
{
    // Update DIS_FWD_OOA bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::CHG_CTRL3, mask, disable ? mask : 0);
}

// --- CHG_CTRL4 (REG 0x13) ---
// Charger control: ACDRV gate drivers, switching frequency, protections, and detection triggers.
// [7] EN_ACDRV2        - Enable external ACFET2 / RBFET2 gate driver.
//                        NOTE: This bit may be locked to 0 depending on device configuration.
// [6] EN_ACDRV1        - Enable external ACFET1 / RBFET1 gate driver.
//                        NOTE: This bit may be locked to 0 depending on device configuration.
// [5] PWM_FREQ         - Switching frequency selection
//                        0: 1.5 MHz
//                        1: 750 kHz
// [4] DIS_STAT         - Disable STAT pin output
//                        0: STAT enabled
//                        1: STAT disabled
// [3] DIS_VSYS_SHORT   - Disable VSYS short-circuit hiccup protection in forward mode
//                        0: protection enabled
//                        1: protection disabled
// [2] DIS_VOTG_UVP     - Disable VOTG undervoltage hiccup protection in OTG mode
//                        0: protection enabled
//                        1: protection disabled
// [1] FORCE_VINDPM_DET - Force VINDPM detection (write '1' to trigger, self-clearing)
// [0] EN_IBUS_OCP      - Enable IBUS over-current protection (OCP) in forward mode

bool BQ25672::getChargerControl4Raw(uint8_t &out)
{
    // Read raw CHG_CTRL4 register value
    return read8(REG::CHG_CTRL4, out);
}

// --- Bit 7: EN_ACDRV2 ---

bool BQ25672::getAcdrv2Enabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Extract EN_ACDRV2 bit
    enabled = (reg & (1u << 7)) != 0;
    return true;
}

bool BQ25672::setAcdrv2Enabled(bool enable)
{
    // Update EN_ACDRV2 bit (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::CHG_CTRL4, mask, enable ? mask : 0);
}

// --- Bit 6: EN_ACDRV1 ---

bool BQ25672::getAcdrv1Enabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Extract EN_ACDRV1 bit
    enabled = (reg & (1u << 6)) != 0;
    return true;
}

bool BQ25672::setAcdrv1Enabled(bool enable)
{
    // Update EN_ACDRV1 bit (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::CHG_CTRL4, mask, enable ? mask : 0);
}

// --- Bit 5: PWM_FREQ (switching frequency selection) ---

bool BQ25672::getPwmFrequency(PwmFrequency &f)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Decode PWM_FREQ bit
    f = ((reg & (1u << 5)) != 0)
            ? PwmFrequency::kHz750
            : PwmFrequency::MHz1_5;

    return true;
}

bool BQ25672::setPwmFrequency(PwmFrequency f)
{
    // Update PWM_FREQ bit (bit 5)
    const uint8_t mask = (1u << 5);
    const uint8_t val  = (f == PwmFrequency::kHz750) ? mask : 0;

    return updateBits(REG::CHG_CTRL4, mask, val);
}

// --- Bit 4: DIS_STAT (STAT pin disable) ---

bool BQ25672::getStatPinDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Extract DIS_STAT bit
    disabled = (reg & (1u << 4)) != 0;
    return true;
}

bool BQ25672::setStatPinDisabled(bool disable)
{
    // Update DIS_STAT bit (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::CHG_CTRL4, mask, disable ? mask : 0);
}

// --- Bit 3: DIS_VSYS_SHORT (VSYS short protection disable) ---

bool BQ25672::getVsysShortProtectionDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Extract DIS_VSYS_SHORT bit
    disabled = (reg & (1u << 3)) != 0;
    return true;
}

bool BQ25672::setVsysShortProtectionDisabled(bool disable)
{
    // Update DIS_VSYS_SHORT bit (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::CHG_CTRL4, mask, disable ? mask : 0);
}

// --- Bit 2: DIS_VOTG_UVP (VOTG undervoltage protection disable) ---

bool BQ25672::getVotgUvpProtectionDisabled(bool &disabled)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Extract DIS_VOTG_UVP bit
    disabled = (reg & (1u << 2)) != 0;
    return true;
}

bool BQ25672::setVotgUvpProtectionDisabled(bool disable)
{
    // Update DIS_VOTG_UVP bit (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::CHG_CTRL4, mask, disable ? mask : 0);
}

// --- Bit 1: FORCE_VINDPM_DET ---

// Force a VINDPM detection cycle.
// NOTE: Writing '1' triggers detection and the bit auto-clears afterward.
bool BQ25672::triggerVindpmDetection()
{
    const uint8_t mask = (1u << 1);
    return updateBits(REG::CHG_CTRL4, mask, mask);
}

// --- Bit 0: EN_IBUS_OCP (IBUS over-current protection enable) ---

bool BQ25672::getIbusOcpEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL4 register state
    if (!getChargerControl4Raw(reg))
        return false;

    // Extract EN_IBUS_OCP bit
    enabled = (reg & 0x01) != 0;
    return true;
}

bool BQ25672::setIbusOcpEnabled(bool enable)
{
    // Update EN_IBUS_OCP bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::CHG_CTRL4, mask, enable ? mask : 0);
}

// --- CHG_CTRL5 (REG 0x14) ---
// Charger control: ship-FET presence, discharge sensing/regulation, and current-limit regulation sources.
// [7]   SFET_PRESENT - Ship FET populated indicator.
//                      When set, ship-FET related features are enabled.
// [6]   Reserved     - Reserved bit (preserved).
// [5]   EN_IBAT      - Enable IBAT discharge current sensing (for battery discharge path).
// [4:3] IBAT_REG[1:0]- Battery discharging current regulation level in OTG mode.
// [2]   EN_IINDPM    - Enable internal IINDPM regulation loop.
// [1]   EN_EXTILIM   - Enable external input current limit regulation via ILIM_HIZ pin.
// [0]   EN_BATOC     - Enable battery discharging current over-current protection (OCP).
//
// NOTE: If SFET_PRESENT = 0, some ship-FET related controls in other registers
//       may be locked to 0 (hardware feature not available).

bool BQ25672::getChargerControl5Raw(uint8_t &out)
{
    // Read raw CHG_CTRL5 register value
    return read8(REG::CHG_CTRL5, out);
}

// --- Bit 7: SFET_PRESENT ---

bool BQ25672::getShipFetPresent(bool &present)
{
    uint8_t reg;

    // Read current CHG_CTRL5 register state
    if (!getChargerControl5Raw(reg))
        return false;

    // Extract SFET_PRESENT bit
    present = (reg & (1u << 7)) != 0;
    return true;
}

bool BQ25672::setShipFetPresent(bool present)
{
    // Update SFET_PRESENT bit (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::CHG_CTRL5, mask, present ? mask : 0);
}

// --- Bit 5: EN_IBAT (battery discharge current sensing enable) ---

bool BQ25672::getIbatDischargeSensingEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL5 register state
    if (!getChargerControl5Raw(reg))
        return false;

    // Extract EN_IBAT bit
    enabled = (reg & (1u << 5)) != 0;
    return true;
}

bool BQ25672::setIbatDischargeSensingEnabled(bool enable)
{
    // Update EN_IBAT bit (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::CHG_CTRL5, mask, enable ? mask : 0);
}

// --- Bits 4:3: IBAT_REG (OTG battery discharge regulation level) ---

bool BQ25672::getIbatRegulationOtg(IbatRegOtg &r)
{
    uint8_t reg;

    // Read current CHG_CTRL5 register state
    if (!getChargerControl5Raw(reg))
        return false;

    // Extract IBAT_REG field (bits [4:3])
    r = static_cast<IbatRegOtg>((reg >> 3) & 0x03);
    return true;
}

bool BQ25672::setIbatRegulationOtg(IbatRegOtg r)
{
    // Update IBAT_REG field (bits [4:3])
    const uint8_t mask = 0b00011000;
    const uint8_t val  = (static_cast<uint8_t>(r) & 0x03) << 3;
    return updateBits(REG::CHG_CTRL5, mask, val);
}

// --- Bit 2: EN_IINDPM (internal input current regulation enable) ---

bool BQ25672::getInternalIindpmEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL5 register state
    if (!getChargerControl5Raw(reg))
        return false;

    // Extract EN_IINDPM bit
    enabled = (reg & (1u << 2)) != 0;
    return true;
}

bool BQ25672::setInternalIindpmEnabled(bool enable)
{
    // Update EN_IINDPM bit (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::CHG_CTRL5, mask, enable ? mask : 0);
}

// --- Bit 1: EN_EXTILIM (external ILIM_HIZ current limit enable) ---

bool BQ25672::getExternalIlimEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL5 register state
    if (!getChargerControl5Raw(reg))
        return false;

    // Extract EN_EXTILIM bit
    enabled = (reg & (1u << 1)) != 0;
    return true;
}

bool BQ25672::setExternalIlimEnabled(bool enable)
{
    // Update EN_EXTILIM bit (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::CHG_CTRL5, mask, enable ? mask : 0);
}

// --- Bit 0: EN_BATOC (battery discharge OCP enable) ---

bool BQ25672::getBatteryDischargeOcpEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current CHG_CTRL5 register state
    if (!getChargerControl5Raw(reg))
        return false;

    // Extract EN_BATOC bit
    enabled = (reg & 0x01) != 0;
    return true;
}

bool BQ25672::setBatteryDischargeOcpEnabled(bool enable)
{
    // Update EN_BATOC bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::CHG_CTRL5, mask, enable ? mask : 0);
}

// --- MPPT / temperature / NTC ---

// --- MPPT_CTRL (REG 0x15) ---
// MPPT (Maximum Power Point Tracking) VOC-based configuration.
// The device periodically measures the open-circuit voltage (VOC) of the input source
// by stopping switching, then sets VINDPM as a fraction of the measured VOC.
// [7:5] VOC_PCT[2:0]  - Target VINDPM ratio as a percentage of measured VOC.
// [4:3] VOC_DLY[1:0]  - Delay between stopping switching and sampling VOC.
// [2:1] VOC_RATE[1:0] - Interval between VOC measurements.
// [0]   EN_MPPT       - Enable MPPT VOC measurement algorithm.

bool BQ25672::getMpptControlRaw(uint8_t &out)
{
    // Read raw MPPT_CTRL register value
    return read8(REG::MPPT_CTRL, out);
}

// --- Bit 0: EN_MPPT ---

bool BQ25672::getMpptEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current MPPT_CTRL register state
    if (!getMpptControlRaw(reg))
        return false;

    // Extract EN_MPPT bit
    enabled = (reg & 0x01) != 0;
    return true;
}

bool BQ25672::setMpptEnabled(bool enable)
{
    // Update EN_MPPT bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::MPPT_CTRL, mask, enable ? mask : 0);
}

// --- Bits 7:5: VOC_PCT (VINDPM/VOC ratio selection) ---

bool BQ25672::getVocPct(VocPct &p)
{
    uint8_t reg;

    // Read current MPPT_CTRL register state
    if (!getMpptControlRaw(reg))
        return false;

    // Extract VOC_PCT field (bits [7:5])
    p = static_cast<VocPct>((reg >> 5) & 0x07);
    return true;
}

bool BQ25672::setVocPct(VocPct p)
{
    // Update VOC_PCT field (bits [7:5])
    const uint8_t mask = 0b11100000;
    const uint8_t val  = (static_cast<uint8_t>(p) & 0x07) << 5;
    return updateBits(REG::MPPT_CTRL, mask, val);
}

bool BQ25672::getVocPct_permille(uint16_t &permille)
{
    // Convert VOC_PCT enum into permille (‰) for easier UI/logging
    VocPct p;
    if (!getVocPct(p))
        return false;

    // Values are fractional steps of VOC (e.g., 0.5625 * VOC)
    switch (p)
    {
    case VocPct::P0_5625:
        permille = 562;
        return true;
    case VocPct::P0_6250:
        permille = 625;
        return true;
    case VocPct::P0_6875:
        permille = 688;
        return true;
    case VocPct::P0_7500:
        permille = 750;
        return true;
    case VocPct::P0_8125:
        permille = 813;
        return true;
    case VocPct::P0_8750:
        permille = 875;
        return true;
    case VocPct::P0_9375:
        permille = 938;
        return true;
    case VocPct::P1_0000:
        permille = 1000;
        return true;
    default:
        // Unknown / invalid enum value
        return false;
    }
}

// --- Bits 4:3: VOC_DLY (delay before VOC sampling) ---

bool BQ25672::getVocDelay(VocDelay &d)
{
    uint8_t reg;

    // Read current MPPT_CTRL register state
    if (!getMpptControlRaw(reg))
        return false;

    // Extract VOC_DLY field (bits [4:3])
    d = static_cast<VocDelay>((reg >> 3) & 0x03);
    return true;
}

bool BQ25672::setVocDelay(VocDelay d)
{
    // Update VOC_DLY field (bits [4:3])
    const uint8_t mask = 0b00011000;
    const uint8_t val  = (static_cast<uint8_t>(d) & 0x03) << 3;
    return updateBits(REG::MPPT_CTRL, mask, val);
}

bool BQ25672::getVocDelay_ms(uint32_t &ms)
{
    // Convert VOC_DLY enum into milliseconds for easier UI/logging
    VocDelay d;
    if (!getVocDelay(d))
        return false;

    switch (d)
    {
    case VocDelay::Ms50:
        ms = 50;
        return true;
    case VocDelay::Ms300:
        ms = 300;
        return true;
    case VocDelay::S2:
        ms = 2000;
        return true;
    case VocDelay::S5:
        ms = 5000;
        return true;
    default:
        return false;
    }
}

// --- Bits 2:1: VOC_RATE (VOC measurement interval) ---

bool BQ25672::getVocRate(VocRate &r)
{
    uint8_t reg;

    // Read current MPPT_CTRL register state
    if (!getMpptControlRaw(reg))
        return false;

    // Extract VOC_RATE field (bits [2:1])
    r = static_cast<VocRate>((reg >> 1) & 0x03);
    return true;
}

bool BQ25672::setVocRate(VocRate r)
{
    // Update VOC_RATE field (bits [2:1])
    const uint8_t mask = 0b00000110;
    const uint8_t val  = (static_cast<uint8_t>(r) & 0x03) << 1;
    return updateBits(REG::MPPT_CTRL, mask, val);
}

bool BQ25672::getVocRate_s(uint32_t &s)
{
    // Convert VOC_RATE enum into seconds for easier UI/logging
    VocRate r;
    if (!getVocRate(r))
        return false;

    switch (r)
    {
    case VocRate::S30:
        s = 30;
        return true;
    case VocRate::Min2:
        s = 120;
        return true;
    case VocRate::Min10:
        s = 600;
        return true;
    case VocRate::Min30:
        s = 1800;
        return true;
    default:
        return false;
    }
}

// --- TEMP_CTRL (REG 0x16) ---
// Temperature-related configuration and input pull-down controls.
// [7:6] TREG[1:0]   - Thermal regulation temperature threshold.
//                     Above this temperature, charging current is reduced.
// [5:4] TSHUT[1:0]  - Thermal shutdown temperature threshold.
//                     Exceeding this temperature triggers a thermal shutdown.
// [3]   VBUS_PD_EN  - Enable VBUS pull-down resistor (~6 kΩ).
// [2]   VAC1_PD_EN  - Enable VAC1 pull-down resistor.
// [1]   VAC2_PD_EN  - Enable VAC2 pull-down resistor.
// [0]   Reserved    - Reserved bit (preserved).

bool BQ25672::getTemperatureControlRaw(uint8_t &out)
{
    // Read raw TEMP_CTRL register value
    return read8(REG::TEMP_CTRL, out);
}

// --- Bits 7:6: TREG (thermal regulation threshold) ---

bool BQ25672::getThermalRegThreshold(ThermalRegThreshold &t)
{
    uint8_t reg;

    // Read current TEMP_CTRL register state
    if (!getTemperatureControlRaw(reg))
        return false;

    // Extract TREG field (bits [7:6])
    t = static_cast<ThermalRegThreshold>((reg >> 6) & 0x03);
    return true;
}

bool BQ25672::setThermalRegThreshold(ThermalRegThreshold t)
{
    // Update TREG field (bits [7:6])
    const uint8_t mask = 0b11000000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 6;
    return updateBits(REG::TEMP_CTRL, mask, val);
}

bool BQ25672::getThermalRegThreshold_C(uint16_t &celsius)
{
    // Convert TREG enum into degrees Celsius
    ThermalRegThreshold t;
    if (!getThermalRegThreshold(t))
        return false;

    switch (t)
    {
    case ThermalRegThreshold::C60:
        celsius = 60;
        return true;
    case ThermalRegThreshold::C80:
        celsius = 80;
        return true;
    case ThermalRegThreshold::C100:
        celsius = 100;
        return true;
    case ThermalRegThreshold::C120:
        celsius = 120;
        return true;
    default:
        return false;
    }
}

// --- Bits 5:4: TSHUT (thermal shutdown threshold) ---

bool BQ25672::getThermalShutdownThreshold(ThermalShutdownThreshold &t)
{
    uint8_t reg;

    // Read current TEMP_CTRL register state
    if (!getTemperatureControlRaw(reg))
        return false;

    // Extract TSHUT field (bits [5:4])
    t = static_cast<ThermalShutdownThreshold>((reg >> 4) & 0x03);
    return true;
}

bool BQ25672::setThermalShutdownThreshold(ThermalShutdownThreshold t)
{
    // Update TSHUT field (bits [5:4])
    const uint8_t mask = 0b00110000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 4;
    return updateBits(REG::TEMP_CTRL, mask, val);
}

bool BQ25672::getThermalShutdownThreshold_C(uint16_t &celsius)
{
    // Convert TSHUT enum into degrees Celsius
    ThermalShutdownThreshold t;
    if (!getThermalShutdownThreshold(t))
        return false;

    switch (t)
    {
    case ThermalShutdownThreshold::C150:
        celsius = 150;
        return true;
    case ThermalShutdownThreshold::C130:
        celsius = 130;
        return true;
    case ThermalShutdownThreshold::C120:
        celsius = 120;
        return true;
    case ThermalShutdownThreshold::C85:
        celsius = 85;
        return true;
    default:
        return false;
    }
}

// --- Bit 3: VBUS_PD_EN (VBUS pull-down enable) ---

bool BQ25672::getVbusPullDownEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TEMP_CTRL register state
    if (!getTemperatureControlRaw(reg))
        return false;

    // Extract VBUS_PD_EN bit
    enabled = (reg & (1u << 3)) != 0;
    return true;
}

bool BQ25672::setVbusPullDownEnabled(bool enable)
{
    // Update VBUS_PD_EN bit (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::TEMP_CTRL, mask, enable ? mask : 0);
}

// --- Bit 2: VAC1_PD_EN (VAC1 pull-down enable) ---

bool BQ25672::getVac1PullDownEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TEMP_CTRL register state
    if (!getTemperatureControlRaw(reg))
        return false;

    // Extract VAC1_PD_EN bit
    enabled = (reg & (1u << 2)) != 0;
    return true;
}

bool BQ25672::setVac1PullDownEnabled(bool enable)
{
    // Update VAC1_PD_EN bit (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::TEMP_CTRL, mask, enable ? mask : 0);
}

// --- Bit 1: VAC2_PD_EN (VAC2 pull-down enable) ---

bool BQ25672::getVac2PullDownEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current TEMP_CTRL register state
    if (!getTemperatureControlRaw(reg))
        return false;

    // Extract VAC2_PD_EN bit
    enabled = (reg & (1u << 1)) != 0;
    return true;
}

bool BQ25672::setVac2PullDownEnabled(bool enable)
{
    // Update VAC2_PD_EN bit (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::TEMP_CTRL, mask, enable ? mask : 0);
}

// --- NTC_CTRL0 (REG 0x17) ---
// JEITA temperature-based charging configuration.
// These settings define how charge voltage and current are reduced
// when the battery temperature enters JEITA-defined regions.
// [7:5] JEITA_VSET[2:0]  - Charge voltage setting in JEITA high-temperature region
//                          (TWARN .. THOT).
// [4:3] JEITA_ISETH[1:0] - Charge current setting in JEITA high-temperature region
//                          (TWARN .. THOT).
// [2:1] JEITA_ISETC[1:0] - Charge current setting in JEITA low-temperature region
//                          (TCOLD .. TCOOL).
// [0]   Reserved         - Reserved bit (preserved).

bool BQ25672::getNtcControl0Raw(uint8_t &out)
{
    // Read raw NTC_CTRL0 register value
    return read8(REG::NTC_CTRL0, out);
}

// --- Bits 7:5: JEITA_VSET (high-temperature charge voltage selection) ---

bool BQ25672::getJeitaVsetHigh(JeitaVsetHigh &v)
{
    uint8_t reg;

    // Read current NTC_CTRL0 register state
    if (!getNtcControl0Raw(reg))
        return false;

    // Extract JEITA_VSET field (bits [7:5])
    v = static_cast<JeitaVsetHigh>((reg >> 5) & 0x07);
    return true;
}

bool BQ25672::setJeitaVsetHigh(JeitaVsetHigh v)
{
    // Update JEITA_VSET field (bits [7:5])
    const uint8_t mask = 0b11100000;
    const uint8_t val  = (static_cast<uint8_t>(v) & 0x07) << 5;
    return updateBits(REG::NTC_CTRL0, mask, val);
}

// --- Bits 4:3: JEITA_ISETH (high-temperature charge current selection) ---

bool BQ25672::getJeitaIsetHigh(JeitaIsetHigh &i)
{
    uint8_t reg;

    // Read current NTC_CTRL0 register state
    if (!getNtcControl0Raw(reg))
        return false;

    // Extract JEITA_ISETH field (bits [4:3])
    i = static_cast<JeitaIsetHigh>((reg >> 3) & 0x03);
    return true;
}

bool BQ25672::setJeitaIsetHigh(JeitaIsetHigh i)
{
    // Update JEITA_ISETH field (bits [4:3])
    const uint8_t mask = 0b00011000;
    const uint8_t val  = (static_cast<uint8_t>(i) & 0x03) << 3;
    return updateBits(REG::NTC_CTRL0, mask, val);
}

// --- Bits 2:1: JEITA_ISETC (low-temperature charge current selection) ---

bool BQ25672::getJeitaIsetCold(JeitaIsetCold &i)
{
    uint8_t reg;

    // Read current NTC_CTRL0 register state
    if (!getNtcControl0Raw(reg))
        return false;

    // Extract JEITA_ISETC field (bits [2:1])
    i = static_cast<JeitaIsetCold>((reg >> 1) & 0x03);
    return true;
}

bool BQ25672::setJeitaIsetCold(JeitaIsetCold i)
{
    // Update JEITA_ISETC field (bits [2:1])
    const uint8_t mask = 0b00000110;
    const uint8_t val  = (static_cast<uint8_t>(i) & 0x03) << 1;
    return updateBits(REG::NTC_CTRL0, mask, val);
}

// --- NTC_CTRL1 (REG 0x18) ---
// NTC / TS threshold configuration for JEITA and OTG mode.
// NOTE: TS thresholds are expressed as percentages of REGN and the corresponding
//       temperature depends on the external NTC resistor network.
// [7:6] TS_COOL[1:0] - JEITA VT2 rising threshold (%REGN). Typically maps to TCOOL.
// [5:4] TS_WARM[1:0] - JEITA VT3 falling threshold (%REGN). Typically maps to TWARM.
// [3:2] BHOT[1:0]    - OTG mode TS HOT temperature threshold selection.
// [1]   BCOLD        - OTG mode TS COLD temperature threshold selection.
// [0]   TS_IGNORE    - Ignore TS feedback (TS always considered valid/good).

bool BQ25672::getNtcControl1Raw(uint8_t &out)
{
    // Read raw NTC_CTRL1 register value
    return read8(REG::NTC_CTRL1, out);
}

// --- Bits 7:6: TS_COOL (JEITA cool threshold) ---

bool BQ25672::getTsCoolThreshold(TsCoolThreshold &t)
{
    uint8_t reg;

    // Read current NTC_CTRL1 register state
    if (!getNtcControl1Raw(reg))
        return false;

    // Extract TS_COOL field (bits [7:6])
    t = static_cast<TsCoolThreshold>((reg >> 6) & 0x03);
    return true;
}

bool BQ25672::setTsCoolThreshold(TsCoolThreshold t)
{
    // Update TS_COOL field (bits [7:6])
    const uint8_t mask = 0b11000000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 6;
    return updateBits(REG::NTC_CTRL1, mask, val);
}

// Optional helper: approximate temperature in °C for TS_COOL selections.
// NOTE: These values are approximate and assume the reference NTC network from the datasheet.
bool BQ25672::getTsCoolApprox_C(int16_t &celsius)
{
    TsCoolThreshold t;
    if (!getTsCoolThreshold(t))
        return false;

    switch (t)
    {
    case TsCoolThreshold::P71_1:
        celsius = 5;
        return true;
    case TsCoolThreshold::P68_4:
        celsius = 10;
        return true;
    case TsCoolThreshold::P65_5:
        celsius = 15;
        return true;
    case TsCoolThreshold::P62_4:
        celsius = 20;
        return true;
    default:
        return false;
    }
}

// --- Bits 5:4: TS_WARM (JEITA warm threshold) ---

bool BQ25672::getTsWarmThreshold(TsWarmThreshold &t)
{
    uint8_t reg;

    // Read current NTC_CTRL1 register state
    if (!getNtcControl1Raw(reg))
        return false;

    // Extract TS_WARM field (bits [5:4])
    t = static_cast<TsWarmThreshold>((reg >> 4) & 0x03);
    return true;
}

bool BQ25672::setTsWarmThreshold(TsWarmThreshold t)
{
    // Update TS_WARM field (bits [5:4])
    const uint8_t mask = 0b00110000;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 4;
    return updateBits(REG::NTC_CTRL1, mask, val);
}

// Optional helper: approximate temperature in °C for TS_WARM selections.
// NOTE: These values are approximate and assume the reference NTC network from the datasheet.
bool BQ25672::getTsWarmApprox_C(int16_t &celsius)
{
    TsWarmThreshold t;
    if (!getTsWarmThreshold(t))
        return false;

    switch (t)
    {
    case TsWarmThreshold::P48_4:
        celsius = 40;
        return true;
    case TsWarmThreshold::P44_8:
        celsius = 45;
        return true;
    case TsWarmThreshold::P41_2:
        celsius = 50;
        return true;
    case TsWarmThreshold::P37_7:
        celsius = 55;
        return true;
    default:
        return false;
    }
}

// --- Bits 3:2: BHOT (OTG-mode hot threshold) ---

bool BQ25672::getOtgHotThreshold(OtgHotThreshold &t)
{
    uint8_t reg;

    // Read current NTC_CTRL1 register state
    if (!getNtcControl1Raw(reg))
        return false;

    // Extract BHOT field (bits [3:2])
    t = static_cast<OtgHotThreshold>((reg >> 2) & 0x03);
    return true;
}

bool BQ25672::setOtgHotThreshold(OtgHotThreshold t)
{
    // Update BHOT field (bits [3:2])
    const uint8_t mask = 0b00001100;
    const uint8_t val  = (static_cast<uint8_t>(t) & 0x03) << 2;
    return updateBits(REG::NTC_CTRL1, mask, val);
}

bool BQ25672::getOtgHotThreshold_C(int16_t &celsius, bool &disabled)
{
    // Convert BHOT selection into degrees Celsius when supported
    OtgHotThreshold t;
    if (!getOtgHotThreshold(t))
        return false;

    // Some configurations allow disabling the OTG hot threshold
    disabled = (t == OtgHotThreshold::Disabled);
    if (disabled)
    {
        celsius = 0;
        return true;
    }

    switch (t)
    {
    case OtgHotThreshold::C55:
        celsius = 55;
        return true;
    case OtgHotThreshold::C60:
        celsius = 60;
        return true;
    case OtgHotThreshold::C65:
        celsius = 65;
        return true;
    default:
        return false;
    }
}

// --- Bit 1: BCOLD (OTG-mode cold threshold) ---

bool BQ25672::getOtgColdThreshold(OtgColdThreshold &t)
{
    uint8_t reg;

    // Read current NTC_CTRL1 register state
    if (!getNtcControl1Raw(reg))
        return false;

    // Decode BCOLD bit
    t = ((reg & (1u << 1)) != 0)
            ? OtgColdThreshold::Cneg20
            : OtgColdThreshold::Cneg10;

    return true;
}

bool BQ25672::setOtgColdThreshold(OtgColdThreshold t)
{
    // Update BCOLD bit (bit 1)
    const uint8_t mask = (1u << 1);
    const uint8_t val  = (t == OtgColdThreshold::Cneg20) ? mask : 0;
    return updateBits(REG::NTC_CTRL1, mask, val);
}

// --- Bit 0: TS_IGNORE (ignore TS feedback) ---

bool BQ25672::getTsIgnoreEnabled(bool &enabled)
{
    uint8_t reg;

    // Read current NTC_CTRL1 register state
    if (!getNtcControl1Raw(reg))
        return false;

    // Extract TS_IGNORE bit
    enabled = (reg & 0x01) != 0;
    return true;
}

bool BQ25672::setTsIgnoreEnabled(bool enable)
{
    // Update TS_IGNORE bit (bit 0)
    const uint8_t mask = 0x01;
    return updateBits(REG::NTC_CTRL1, mask, enable ? mask : 0);
}

// --- ICO_ILIM (REG 0x19) ---
// ICO-derived input current limit (read-only).
// ICO_ILIM[8:0]: 0 mA offset, 10 mA step.
// The value reflects the input current limit determined by:
//  - the Input Current Optimizer (ICO), or
//  - the external ILIM_HIZ pin (if enabled).
// Effective range: 100 mA .. 3300 mA (values below are clamped internally).

bool BQ25672::getIcoInputCurrentLimit_mA(uint16_t &ma)
{
    uint16_t raw;

    // Read raw 16-bit ICO_ILIM register value
    if (!read16(REG::ICO_ILIM, raw))
        return false;

    // Extract ICO_ILIM field (bits [8:0])
    const uint16_t code = raw & 0x01FF;

    // Convert register code to milliamps
    // ICO_ILIM = code * 10 mA
    ma = code * 10;

    // Safety clamp to datasheet-defined limits
    if (ma < 100)
        ma = 100;    // clamped low / minimum supported value
    if (ma > 3300)
        ma = 3300;   // datasheet maximum

    return true;
}

// --- Status registers ---

// --- STAT0 (REG 0x1B) ---
// Primary power and regulation status.
// [7] IINDPM_STAT        - Device is in input current regulation
//                          (IINDPM in forward mode / IOTG regulation in OTG mode).
// [6] VINDPM_STAT        - Device is in input voltage regulation
//                          (VINDPM in forward mode / VOTG regulation in OTG mode).
// [5] WD_STAT            - Watchdog timer has expired.
// [4] Reserved           - Reserved bit.
// [3] PG_STAT            - Power-good indicator (valid input source detected).
// [2] AC2_PRESENT_STAT   - VAC2 input present.
// [1] AC1_PRESENT_STAT   - VAC1 input present.
// [0] VBUS_PRESENT_STAT  - VBUS input present.

bool BQ25672::getStatus0Raw(uint8_t &out)
{
    // Read raw STAT0 register value
    return read8(REG::STAT0, out);
}

bool BQ25672::getStatus0(Stat0 &s)
{
    uint8_t v;

    // Read STAT0 register
    if (!getStatus0Raw(v))
        return false;

    // Decode regulation status
    s.iindpm_or_iotg    = (v & (1u << 7)) != 0;
    s.vindpm_or_votg    = (v & (1u << 6)) != 0;

    // Decode watchdog status
    s.watchdog_expired = (v & (1u << 5)) != 0;

    // Decode power/input presence status
    s.power_good       = (v & (1u << 3)) != 0;
    s.vac2_present     = (v & (1u << 2)) != 0;
    s.vac1_present     = (v & (1u << 1)) != 0;
    s.vbus_present     = (v & 0x01) != 0;

    return true;
}

// --- STAT1 (REG 0x1C) ---
// Charging and input source classification status.
// [7:5] CHG_STAT[2:0]    - Charging state machine status
//                          (e.g. not charging, pre-charge, fast charge, termination, etc.).
// [4:1] VBUS_STAT[3:0]   - Detected VBUS source type and adapter classification.
//                          Encodes USB/adapter type as determined by BC1.2 or other detection.
// [0]   BC1_2_DONE_STAT  - BC1.2 / non-standard charger detection completed.

bool BQ25672::getStatus1Raw(uint8_t &out)
{
    // Read raw STAT1 register value
    return read8(REG::STAT1, out);
}

bool BQ25672::getStatus1(Stat1 &s)
{
    uint8_t v;

    // Read STAT1 register
    if (!getStatus1Raw(v))
        return false;

    // Decode charge state machine status
    s.chg_status  = static_cast<ChargeStatus>((v >> 5) & 0x07);

    // Decode detected VBUS source type
    s.vbus_status = static_cast<VbusStatus>((v >> 1) & 0x0F);

    // Decode BC1.2 detection completion flag
    s.bc12_done   = (v & 0x01) != 0;

    return true;
}

// --- STAT2 (REG 0x1D) ---
// Advanced status: ICO state, thermal regulation, detection activity, and battery presence.
// [7:6] ICO_STAT[1:0]      - Input Current Optimizer (ICO) status.
// [5:3] Reserved           - Reserved bits.
// [2]   TREG_STAT          - Thermal regulation active.
//                            Charging current is being reduced due to temperature.
// [1]   DPDM_STAT          - D+/D- detection in progress.
// [0]   VBAT_PRESENT_STAT  - Battery present indicator
//                            (VBAT > VBAT_UVLOZ threshold).

bool BQ25672::getStatus2Raw(uint8_t &out)
{
    // Read raw STAT2 register value
    return read8(REG::STAT2, out);
}

bool BQ25672::getStatus2(Stat2 &s)
{
    uint8_t v;

    // Read STAT2 register
    if (!getStatus2Raw(v))
        return false;

    // Decode ICO status
    s.ico_status           = static_cast<IcoStatus>((v >> 6) & 0x03);

    // Decode thermal regulation status
    s.thermal_regulation   = (v & (1u << 2)) != 0;

    // Decode D+/D- detection activity
    s.dpdm_ongoing         = (v & (1u << 1)) != 0;

    // Decode battery presence flag
    s.vbat_present         = (v & 0x01) != 0;

    return true;
}

// --- STAT3 (REG 0x1E) ---
// Hardware presence, ADC activity, VSYS regulation, and safety timer status.
// [7] ACRB2_STAT        - ACFET2 / RBFET2 detected as populated.
// [6] ACRB1_STAT        - ACFET1 / RBFET1 detected as populated.
// [5] ADC_DONE_STAT     - ADC conversion completed (valid in one-shot ADC mode only).
// [4] VSYS_STAT         - VSYSMIN regulation active
//                         (VBAT below VSYSMIN, system supplied from input).
// [3] CHG_TMR_STAT      - Fast charge safety timer expired.
// [2] TRICHG_TMR_STAT   - Trickle charge safety timer expired.
// [1] PRECHG_TMR_STAT   - Pre-charge safety timer expired.
// [0] Reserved          - Reserved bit.

bool BQ25672::getStatus3Raw(uint8_t &out)
{
    // Read raw STAT3 register value
    return read8(REG::STAT3, out);
}

bool BQ25672::getStatus3(Stat3 &s)
{
    uint8_t v;

    // Read STAT3 register
    if (!getStatus3Raw(v))
        return false;

    // Decode external FET population status
    s.acrb2_placed            = (v & (1u << 7)) != 0;
    s.acrb1_placed            = (v & (1u << 6)) != 0;

    // Decode ADC conversion completion flag
    s.adc_done                = (v & (1u << 5)) != 0;

    // Decode VSYSMIN regulation status
    s.vsysmin_regulation      = (v & (1u << 4)) != 0;

    // Decode safety timer expiration flags
    s.chg_timer_expired       = (v & (1u << 3)) != 0;
    s.trickle_timer_expired   = (v & (1u << 2)) != 0;
    s.precharge_timer_expired = (v & (1u << 1)) != 0;

    return true;
}

// --- STAT4 (REG 0x1F) ---
// Battery and TS (NTC) temperature status.
// This register reflects the current temperature region detected on the TS pin
// according to JEITA thresholds.
// [7:5] Reserved
// [4] VBATOTG_LOW_STAT - Battery voltage too low to allow OTG operation.
// [3] TS_COLD_STAT     - TS detected in COLD temperature range.
// [2] TS_COOL_STAT     - TS detected in COOL temperature range.
// [1] TS_WARM_STAT     - TS detected in WARM temperature range.
// [0] TS_HOT_STAT      - TS detected in HOT temperature range.
//
// NOTE: Normally, only one TS_* flag should be active at a time.
//       Multiple bits set indicates an invalid or transient TS state.

bool BQ25672::getStatus4Raw(uint8_t &out)
{
    // Read raw STAT4 register value
    return read8(REG::STAT4, out);
}

bool BQ25672::getStatus4(Stat4 &s)
{
    uint8_t v;

    // Read STAT4 register
    if (!read8(REG::STAT4, v))
        return false;

    // Decode battery and temperature status flags
    s.vbat_otg_too_low = (v & (1u << 4)) != 0;
    s.ts_cold          = (v & (1u << 3)) != 0;
    s.ts_cool          = (v & (1u << 2)) != 0;
    s.ts_warm          = (v & (1u << 1)) != 0;
    s.ts_hot           = (v & 0x01) != 0;

    return true;
}

// Convert TS status bits into a single logical temperature range.
// This helper simplifies interpretation of JEITA temperature regions.
BQ25672::TsRange BQ25672::getTsRangeFromStat4(const Stat4 &s)
{
    // Encode TS flags into a bitfield for compact evaluation
    const uint8_t bits =
        (s.ts_cold ? 1u : 0u) |
        (s.ts_cool ? 2u : 0u) |
        (s.ts_warm ? 4u : 0u) |
        (s.ts_hot  ? 8u : 0u);

    switch (bits)
    {
    case 0:
        // No TS range flags set: TS within normal temperature window
        return TsRange::Normal;
    case 1:
        return TsRange::Cold;
    case 2:
        return TsRange::Cool;
    case 4:
        return TsRange::Warm;
    case 8:
        return TsRange::Hot;
    default:
        // Multiple TS flags set simultaneously (should not normally occur)
        return TsRange::Invalid;
    }
}

// --- Fault status ---

// --- FAULT0 (REG 0x20) ---
// Protection and fault status related to voltage and current limits.
// These flags indicate that a protection mechanism is currently active.
// [7] IBAT_REG_STAT   - Battery discharging current regulation active
//                        (battery discharge current is being limited).
// [6] VBUS_OVP_STAT   - VBUS over-voltage protection active.
// [5] VBAT_OVP_STAT   - Battery over-voltage protection active.
// [4] IBUS_OCP_STAT   - Input bus over-current protection active.
// [3] IBAT_OCP_STAT   - Battery discharge over-current protection active.
// [2] CONV_OCP_STAT   - Converter over-current protection active.
// [1] VAC2_OVP_STAT   - VAC2 over-voltage protection active.
// [0] VAC1_OVP_STAT   - VAC1 over-voltage protection active.

bool BQ25672::getFault0Raw(uint8_t &out)
{
    // Read raw FAULT0 register value
    return read8(REG::FAULT0, out);
}

bool BQ25672::getFault0(Fault0 &f)
{
    uint8_t v;

    // Read FAULT0 register
    if (!getFault0Raw(v))
        return false;

    // Decode protection and fault flags
    f.ibat_regulation = (v & (1u << 7)) != 0;
    f.vbus_ovp        = (v & (1u << 6)) != 0;
    f.vbat_ovp        = (v & (1u << 5)) != 0;
    f.ibus_ocp        = (v & (1u << 4)) != 0;
    f.ibat_ocp        = (v & (1u << 3)) != 0;
    f.conv_ocp        = (v & (1u << 2)) != 0;
    f.vac2_ovp        = (v & (1u << 1)) != 0;
    f.vac1_ovp        = (v & 0x01) != 0;

    return true;
}

// Check if any FAULT0 condition is currently active.
// Useful for high-level fault handling or diagnostics.
bool BQ25672::anyFault0Active(const Fault0 &f)
{
    return f.ibat_regulation ||
           f.vbus_ovp ||
           f.vbat_ovp ||
           f.ibus_ocp ||
           f.ibat_ocp ||
           f.conv_ocp ||
           f.vac2_ovp ||
           f.vac1_ovp;
}

// --- FAULT1 (REG 0x21) ---
// System-level voltage and thermal protection status.
// These flags indicate that a protection mechanism is currently active.
// [7] VSYS_SHORT_STAT  - VSYS short-circuit protection active.
// [6] VSYS_OVP_STAT    - VSYS over-voltage protection active.
// [5] OTG_OVP_STAT     - OTG over-voltage protection active.
// [4] OTG_UVP_STAT     - OTG under-voltage protection active.
// [3] Reserved
// [2] TSHUT_STAT       - Thermal shutdown protection active.
// [1:0] Reserved

bool BQ25672::getFault1Raw(uint8_t &out)
{
    // Read raw FAULT1 register value
    return read8(REG::FAULT1, out);
}

bool BQ25672::getFault1(Fault1 &f)
{
    uint8_t v;

    // Read FAULT1 register
    if (!getFault1Raw(v))
        return false;

    // Decode system and thermal fault flags
    f.vsys_short = (v & (1u << 7)) != 0;
    f.vsys_ovp   = (v & (1u << 6)) != 0;
    f.otg_ovp    = (v & (1u << 5)) != 0;
    f.otg_uvp    = (v & (1u << 4)) != 0;
    f.tshut      = (v & (1u << 2)) != 0;

    return true;
}

// Check if any FAULT1 condition is currently active.
// Useful for system-level fault aggregation and diagnostics.
bool BQ25672::anyFault1Active(const Fault1 &f)
{
    return f.vsys_short ||
           f.vsys_ovp   ||
           f.otg_ovp    ||
           f.otg_uvp    ||
           f.tshut;
}

// --- Charger flags ---

// --- FLAG0 (REG 0x22) ---
// Event / edge-detection flags.
// These flags are set when a rising edge or state change is detected.
// They are typically cleared by reading the register.
// [7] IINDPM_FLAG        - Rising edge detected on IINDPM (forward) / IOTG regulation (OTG).
// [6] VINDPM_FLAG        - Rising edge detected on VINDPM (forward) / VOTG regulation (OTG).
// [5] WD_FLAG            - Watchdog timer expiration event detected.
// [4] POORSRC_FLAG       - Poor input source condition detected.
// [3] PG_FLAG            - Change detected on PG_STAT (power-good status).
// [2] AC2_PRESENT_FLAG   - Change detected on VAC2 present status.
// [1] AC1_PRESENT_FLAG   - Change detected on VAC1 present status.
// [0] VBUS_PRESENT_FLAG  - Change detected on VBUS present status.

bool BQ25672::getFlag0Raw(uint8_t &out)
{
    // Read raw FLAG0 register value
    return read8(REG::FLAG0, out);
}

bool BQ25672::getFlag0(Flag0 &f)
{
    uint8_t v;

    // Read FLAG0 register
    if (!getFlag0Raw(v))
        return false;

    // Decode event flags
    f.iindpm               = (v & (1u << 7)) != 0;
    f.vindpm               = (v & (1u << 6)) != 0;
    f.watchdog             = (v & (1u << 5)) != 0;
    f.poor_source          = (v & (1u << 4)) != 0;
    f.power_good_change    = (v & (1u << 3)) != 0;
    f.vac2_present_change  = (v & (1u << 2)) != 0;
    f.vac1_present_change  = (v & (1u << 1)) != 0;
    f.vbus_present_change  = (v & (1u << 0)) != 0;

    return true;
}

// Check if any FLAG0 event is active.
// Useful for interrupt-style or polling-based event handling.
bool BQ25672::anyFlag0Active(const Flag0 &f)
{
    return f.iindpm ||
           f.vindpm ||
           f.watchdog ||
           f.poor_source ||
           f.power_good_change ||
           f.vac2_present_change ||
           f.vac1_present_change ||
           f.vbus_present_change;
}

// --- FLAG1 (REG 0x23) ---
// Charger event flags.
// These flags indicate that a monitored status has changed.
// They are typically cleared by reading the register.
// [7] CHG_FLAG           - Charge state machine status changed.
// [6] ICO_FLAG           - ICO (Input Current Optimizer) status changed.
// [5] Reserved
// [4] VBUS_FLAG          - VBUS status changed.
// [3] Reserved
// [2] TREG_FLAG          - Thermal regulation threshold event occurred.
// [1] VBAT_PRESENT_FLAG  - Battery present status changed.
// [0] BC1_2_DONE_FLAG    - BC1.2 / non-standard charger detection status changed.

bool BQ25672::getFlag1Raw(uint8_t &out)
{
    // Read raw FLAG1 register value
    return read8(REG::FLAG1, out);
}

bool BQ25672::getFlag1(Flag1 &f)
{
    uint8_t v;

    // Read FLAG1 register
    if (!getFlag1Raw(v))
        return false;

    // Decode event flags
    f.charge_status_change = (v & (1u << 7)) != 0;
    f.ico_status_change    = (v & (1u << 6)) != 0;
    f.vbus_status_change   = (v & (1u << 4)) != 0;
    f.thermal_reg_event    = (v & (1u << 2)) != 0;
    f.vbat_present_change  = (v & (1u << 1)) != 0;
    f.bc12_done_change     = (v & (1u << 0)) != 0;

    return true;
}

// Check if any FLAG1 event is active.
// Useful for event-driven state machines or logging.
bool BQ25672::anyFlag1Active(const Flag1 &f)
{
    return f.charge_status_change ||
           f.ico_status_change ||
           f.vbus_status_change ||
           f.thermal_reg_event ||
           f.vbat_present_change ||
           f.bc12_done_change;
}

// --- FLAG2 (REG 0x24) ---
// Charger event flags related to detection, ADC activity, VSYS regulation,
// and charge safety timers.
// These flags indicate that a specific event has occurred.
// They are typically cleared by reading the register.
// [7] Reserved
// [6] DPDM_DONE_FLAG     - D+/D- detection process completed.
// [5] ADC_DONE_FLAG      - ADC conversion completed (valid in one-shot mode only).
// [4] VSYS_FLAG          - Entered or exited VSYSMIN regulation.
// [3] CHG_TMR_FLAG       - Fast charge safety timer expired event.
// [2] TRICHG_TMR_FLAG    - Trickle charge safety timer expired event.
// [1] PRECHG_TMR_FLAG    - Pre-charge safety timer expired event.
// [0] TOPOFF_TMR_FLAG    - Top-off charge timer expired event.

bool BQ25672::getFlag2Raw(uint8_t &out)
{
    // Read raw FLAG2 register value
    return read8(REG::FLAG2, out);
}

bool BQ25672::getFlag2(Flag2 &f)
{
    uint8_t v;

    // Read FLAG2 register
    if (!getFlag2Raw(v))
        return false;

    // Decode event flags
    f.dpdm_done                  = (v & (1u << 6)) != 0;
    f.adc_done                   = (v & (1u << 5)) != 0;
    f.vsysmin_reg_change         = (v & (1u << 4)) != 0;
    f.fast_charge_timer_expired  = (v & (1u << 3)) != 0;
    f.trickle_timer_expired      = (v & (1u << 2)) != 0;
    f.precharge_timer_expired    = (v & (1u << 1)) != 0;
    f.topoff_timer_expired       = (v & (1u << 0)) != 0;

    return true;
}

// Check if any FLAG2 event is active.
// Useful for handling timer expirations and one-shot ADC completion.
bool BQ25672::anyFlag2Active(const Flag2 &f)
{
    return f.dpdm_done ||
           f.adc_done ||
           f.vsysmin_reg_change ||
           f.fast_charge_timer_expired ||
           f.trickle_timer_expired ||
           f.precharge_timer_expired ||
           f.topoff_timer_expired;
}

// --- FLAG3 (REG 0x25) ---
// Battery and TS (NTC) threshold-crossing event flags.
// These flags are set when a monitored threshold is crossed.
// They are typically cleared by reading the register.
// [7:5] Reserved
// [4] VBATOTG_LOW_FLAG  - Battery voltage dropped below OTG enable threshold.
// [3] TS_COLD_FLAG      - TS crossed cold threshold (T1).
// [2] TS_COOL_FLAG      - TS crossed cool threshold (T2).
// [1] TS_WARM_FLAG      - TS crossed warm threshold (T3).
// [0] TS_HOT_FLAG       - TS crossed hot threshold (T5).

bool BQ25672::getFlag3Raw(uint8_t &out)
{
    // Read raw FLAG3 register value
    return read8(REG::FLAG3, out);
}

bool BQ25672::getFlag3(Flag3 &f)
{
    uint8_t v;

    // Read FLAG3 register
    if (!getFlag3Raw(v))
        return false;

    // Decode threshold-crossing event flags
    f.vbat_otg_low = (v & (1u << 4)) != 0;
    f.ts_cold      = (v & (1u << 3)) != 0;
    f.ts_cool      = (v & (1u << 2)) != 0;
    f.ts_warm      = (v & (1u << 1)) != 0;
    f.ts_hot       = (v & (1u << 0)) != 0;

    return true;
}

// Check if any FLAG3 event is active.
// Useful for reacting to temperature or battery voltage transitions.
bool BQ25672::anyFlag3Active(const Flag3 &f)
{
    return f.vbat_otg_low ||
           f.ts_cold ||
           f.ts_cool ||
           f.ts_warm ||
           f.ts_hot;
}

// --- Fault flags ---

// --- FAULT_FLAG0 (REG 0x26) ---
// Fault entry / transition event flags.
// These flags are set when the device ENTERS a given protection condition
// (or, for some flags, when entering or exiting a regulation state).
// They are typically cleared by reading the register.
// [7] IBAT_REG_FLAG   - Enter or exit battery discharge current regulation event.
// [6] VBUS_OVP_FLAG   - Enter VBUS over-voltage protection event.
// [5] VBAT_OVP_FLAG   - Enter battery over-voltage protection event.
// [4] IBUS_OCP_FLAG   - Enter input bus over-current protection event.
// [3] IBAT_OCP_FLAG   - Enter battery discharge over-current protection event.
// [2] CONV_OCP_FLAG   - Enter converter over-current protection event.
// [1] VAC2_OVP_FLAG   - Enter VAC2 over-voltage protection event.
// [0] VAC1_OVP_FLAG   - Enter VAC1 over-voltage protection event.

bool BQ25672::getFaultFlag0Raw(uint8_t &out)
{
    // Read raw FAULT_FLAG0 register value
    return read8(REG::FAULT_FLAG0, out);
}

bool BQ25672::getFaultFlag0(FaultFlag0 &f)
{
    uint8_t v;

    // Read FAULT_FLAG0 register
    if (!getFaultFlag0Raw(v))
        return false;

    // Decode fault entry / transition flags
    f.ibat_reg = (v & (1u << 7)) != 0;
    f.vbus_ovp = (v & (1u << 6)) != 0;
    f.vbat_ovp = (v & (1u << 5)) != 0;
    f.ibus_ocp = (v & (1u << 4)) != 0;
    f.ibat_ocp = (v & (1u << 3)) != 0;
    f.conv_ocp = (v & (1u << 2)) != 0;
    f.vac2_ovp = (v & (1u << 1)) != 0;
    f.vac1_ovp = (v & (1u << 0)) != 0;

    return true;
}

// Check if any FAULT_FLAG0 event is active.
// Useful for logging fault transitions or interrupt-driven diagnostics.
bool BQ25672::anyFaultFlag0Active(const FaultFlag0 &f)
{
    return f.ibat_reg ||
           f.vbus_ovp ||
           f.vbat_ovp ||
           f.ibus_ocp ||
           f.ibat_ocp ||
           f.conv_ocp ||
           f.vac2_ovp ||
           f.vac1_ovp;
}

// --- FAULT_FLAG1 (REG 0x27) ---
// Fault event flags related to system voltage, OTG operation, and thermal shutdown.
// These flags are set when the device STOPS switching or OTG operation
// due to a protection condition.
// They are typically cleared by reading the register.
// [7] VSYS_SHORT_FLAG  - Switching stopped due to VSYS short-circuit detection.
// [6] VSYS_OVP_FLAG    - Switching stopped due to VSYS over-voltage protection.
// [5] OTG_OVP_FLAG     - OTG operation stopped due to VBUS over-voltage.
// [4] OTG_UVP_FLAG     - OTG operation stopped due to VBUS under-voltage.
// [3] Reserved
// [2] TSHUT_FLAG       - Thermal shutdown threshold event occurred.
// [1:0] Reserved

bool BQ25672::getFaultFlag1Raw(uint8_t &out)
{
    // Read raw FAULT_FLAG1 register value
    return read8(REG::FAULT_FLAG1, out);
}

bool BQ25672::getFaultFlag1(FaultFlag1 &f)
{
    uint8_t v;

    // Read FAULT_FLAG1 register
    if (!getFaultFlag1Raw(v))
        return false;

    // Decode fault trigger events
    f.vsys_short = (v & (1u << 7)) != 0;
    f.vsys_ovp   = (v & (1u << 6)) != 0;
    f.otg_ovp    = (v & (1u << 5)) != 0;
    f.otg_uvp    = (v & (1u << 4)) != 0;
    f.tshut      = (v & (1u << 2)) != 0;

    return true;
}

// Check if any FAULT_FLAG1 event is active.
// Useful for detecting why switching or OTG operation was stopped.
bool BQ25672::anyFaultFlag1Active(const FaultFlag1 &f)
{
    return f.vsys_short ||
           f.vsys_ovp   ||
           f.otg_ovp    ||
           f.otg_uvp    ||
           f.tshut;
}

// --- Masks ---

// --- MASK0 (REG 0x28) ---
// Interrupt mask register for FLAG0-related events.
// Mask bit meaning:
//   0 = Event generates an INT pulse
//   1 = Event does NOT generate an INT pulse (masked)
//
// Masking affects only the INT output; status and flag bits are still updated.
//
// [7] IINDPM_MASK        - Mask IINDPM / IOTG regulation event
// [6] VINDPM_MASK        - Mask VINDPM / VOTG regulation event
// [5] WD_MASK            - Mask watchdog expiration event
// [4] POORSRC_MASK       - Mask poor input source detection event
// [3] PG_MASK            - Mask Power-Good (PG_STAT) toggle event
// [2] AC2_PRESENT_MASK   - Mask VAC2 present status change event
// [1] AC1_PRESENT_MASK   - Mask VAC1 present status change event
// [0] VBUS_PRESENT_MASK  - Mask VBUS present status change event

bool BQ25672::getMask0Raw(uint8_t &out)
{
    // Read raw MASK0 register value
    return read8(REG::MASK0, out);
}

bool BQ25672::setMask0Raw(uint8_t value)
{
    // Write raw MASK0 register value
    return write8(REG::MASK0, value);
}

bool BQ25672::getMask0(Mask0 &m)
{
    uint8_t v;

    // Read MASK0 register
    if (!getMask0Raw(v))
        return false;

    // Decode individual interrupt mask bits
    m.iindpm_masked        = (v & (1u << 7)) != 0;
    m.vindpm_masked        = (v & (1u << 6)) != 0;
    m.wd_masked            = (v & (1u << 5)) != 0;
    m.poor_source_masked   = (v & (1u << 4)) != 0;
    m.pg_masked            = (v & (1u << 3)) != 0;
    m.vac2_present_masked  = (v & (1u << 2)) != 0;
    m.vac1_present_masked  = (v & (1u << 1)) != 0;
    m.vbus_present_masked  = (v & (1u << 0)) != 0;

    return true;
}

bool BQ25672::setMask0(const Mask0 &m)
{
    uint8_t v = 0;

    // Assemble MASK0 register value from structure fields
    if (m.iindpm_masked)        v |= (1u << 7);
    if (m.vindpm_masked)        v |= (1u << 6);
    if (m.wd_masked)            v |= (1u << 5);
    if (m.poor_source_masked)   v |= (1u << 4);
    if (m.pg_masked)            v |= (1u << 3);
    if (m.vac2_present_masked)  v |= (1u << 2);
    if (m.vac1_present_masked)  v |= (1u << 1);
    if (m.vbus_present_masked)  v |= (1u << 0);

    return setMask0Raw(v);
}

// Individual MASK0 setters
// masked = true  -> event does NOT generate INT pulse
// masked = false -> event generates INT pulse
bool BQ25672::setIindpmMask(bool masked)
{
    const uint8_t mask = (1u << 7);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVindpmMask(bool masked)
{
    const uint8_t mask = (1u << 6);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setWatchdogMask(bool masked)
{
    const uint8_t mask = (1u << 5);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setPoorSourceMask(bool masked)
{
    const uint8_t mask = (1u << 4);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setPowerGoodMask(bool masked)
{
    const uint8_t mask = (1u << 3);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVac2PresentMask(bool masked)
{
    const uint8_t mask = (1u << 2);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVac1PresentMask(bool masked)
{
    const uint8_t mask = (1u << 1);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVbusPresentMask(bool masked)
{
    const uint8_t mask = (1u << 0);
    return updateBits(REG::MASK0, mask, masked ? mask : 0);
}

// --- MASK1 (REG 0x29) ---
// Interrupt mask register for FLAG1-related events.
// Mask bit meaning:
//   0 = Event generates an INT pulse
//   1 = Event does NOT generate an INT pulse (masked)
//
// Masking affects only the INT output; status and flag bits are still updated.
//
// [7] CHG_MASK           - Mask charge status change event
// [6] ICO_MASK           - Mask ICO status change event
// [5] Reserved
// [4] VBUS_MASK          - Mask VBUS status change event
// [3] Reserved
// [2] TREG_MASK          - Mask thermal regulation threshold event
// [1] VBAT_PRESENT_MASK  - Mask battery present status change event
// [0] BC1_2_DONE_MASK    - Mask BC1.2 detection done/status change event

bool BQ25672::getMask1Raw(uint8_t &out)
{
    // Read raw MASK1 register value
    return read8(REG::MASK1, out);
}

bool BQ25672::getMask1(Mask1 &m)
{
    uint8_t v;

    // Read MASK1 register
    if (!getMask1Raw(v))
        return false;

    // Decode individual interrupt mask bits
    m.chg_masked          = (v & (1u << 7)) != 0;
    m.ico_masked          = (v & (1u << 6)) != 0;
    m.vbus_masked         = (v & (1u << 4)) != 0;
    m.treg_masked         = (v & (1u << 2)) != 0;
    m.vbat_present_masked = (v & (1u << 1)) != 0;
    m.bc12_done_masked    = (v & (1u << 0)) != 0;

    return true;
}

bool BQ25672::setMask1(const Mask1 &m)
{
    uint8_t v = 0;

    // Assemble MASK1 register value from structure fields
    if (m.chg_masked)          v |= (1u << 7);
    if (m.ico_masked)          v |= (1u << 6);
    if (m.vbus_masked)         v |= (1u << 4);
    if (m.treg_masked)         v |= (1u << 2);
    if (m.vbat_present_masked) v |= (1u << 1);
    if (m.bc12_done_masked)    v |= (1u << 0);

    return write8(REG::MASK1, v);
}

// Per-bit setters
// masked = true  -> event does NOT generate INT pulse
// masked = false -> event generates INT pulse

bool BQ25672::setChgMask(bool masked)
{
    // Mask/unmask CHG_FLAG event (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setIcoMask(bool masked)
{
    // Mask/unmask ICO_FLAG event (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setVbusMask(bool masked)
{
    // Mask/unmask VBUS_FLAG event (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setTregMask(bool masked)
{
    // Mask/unmask TREG_FLAG event (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setVbatPresentMask(bool masked)
{
    // Mask/unmask VBAT_PRESENT_FLAG event (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setBc12DoneMask(bool masked)
{
    // Mask/unmask BC1_2_DONE_FLAG event (bit 0)
    const uint8_t mask = (1u << 0);
    return updateBits(REG::MASK1, mask, masked ? mask : 0);
}

// --- MASK2 (REG 0x2A) ---
// Interrupt mask register for FLAG2-related events.
// Mask bit meaning:
//   0 = Event generates an INT pulse
//   1 = Event does NOT generate an INT pulse (masked)
//
// Masking affects only the INT output; status and flag bits are still updated.
//
// [7] Reserved
// [6] DPDM_DONE_MASK     - Mask D+/D- detection completed event
// [5] ADC_DONE_MASK      - Mask ADC conversion completed event (one-shot mode only)
// [4] VSYS_MASK          - Mask VSYSMIN regulation enter/exit event
// [3] CHG_TMR_MASK       - Mask fast charge safety timer expired event
// [2] TRICHG_TMR_MASK    - Mask trickle charge safety timer expired event
// [1] PRECHG_TMR_MASK    - Mask pre-charge safety timer expired event
// [0] TOPOFF_TMR_MASK    - Mask top-off timer expired event

bool BQ25672::getMask2Raw(uint8_t &out)
{
    // Read raw MASK2 register value
    return read8(REG::MASK2, out);
}

bool BQ25672::getMask2(Mask2 &m)
{
    uint8_t v;

    // Read MASK2 register
    if (!getMask2Raw(v))
        return false;

    // Decode individual interrupt mask bits
    m.dpdm_done_masked         = (v & (1u << 6)) != 0;
    m.adc_done_masked          = (v & (1u << 5)) != 0;
    m.vsysmin_masked           = (v & (1u << 4)) != 0;
    m.fast_charge_timer_masked = (v & (1u << 3)) != 0;
    m.trickle_timer_masked     = (v & (1u << 2)) != 0;
    m.precharge_timer_masked   = (v & (1u << 1)) != 0;
    m.topoff_timer_masked      = (v & (1u << 0)) != 0;

    return true;
}

bool BQ25672::setMask2(const Mask2 &m)
{
    uint8_t v = 0;

    // Assemble MASK2 register value from structure fields
    if (m.dpdm_done_masked)         v |= (1u << 6);
    if (m.adc_done_masked)          v |= (1u << 5);
    if (m.vsysmin_masked)           v |= (1u << 4);
    if (m.fast_charge_timer_masked) v |= (1u << 3);
    if (m.trickle_timer_masked)     v |= (1u << 2);
    if (m.precharge_timer_masked)   v |= (1u << 1);
    if (m.topoff_timer_masked)      v |= (1u << 0);

    return write8(REG::MASK2, v);
}

// Per-bit setters
// masked = true  -> event does NOT generate INT pulse
// masked = false -> event generates INT pulse

bool BQ25672::setDpdmDoneMask(bool masked)
{
    // Mask/unmask DPDM_DONE_FLAG event (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

bool BQ25672::setAdcDoneMask(bool masked)
{
    // Mask/unmask ADC_DONE_FLAG event (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

bool BQ25672::setVsysMinMask(bool masked)
{
    // Mask/unmask VSYS_FLAG event (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

bool BQ25672::setFastChargeTimerMask(bool masked)
{
    // Mask/unmask CHG_TMR_FLAG event (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

bool BQ25672::setTrickleTimerMask(bool masked)
{
    // Mask/unmask TRICHG_TMR_FLAG event (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

bool BQ25672::setPrechargeTimerMask(bool masked)
{
    // Mask/unmask PRECHG_TMR_FLAG event (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

bool BQ25672::setTopoffTimerMask(bool masked)
{
    // Mask/unmask TOPOFF_TMR_FLAG event (bit 0)
    const uint8_t mask = (1u << 0);
    return updateBits(REG::MASK2, mask, masked ? mask : 0);
}

// --- MASK3 (REG 0x2B) ---
// Interrupt mask register for FLAG3-related events (battery and TS thresholds).
// Mask bit meaning:
//   0 = Event generates an INT pulse
//   1 = Event does NOT generate an INT pulse (masked)
//
// Masking affects only the INT output; status and flag bits are still updated.
//
// [7:5] Reserved
// [4] VBATOTG_LOW_MASK  - Mask battery-too-low-for-OTG event
// [3] TS_COLD_MASK      - Mask TS cold threshold crossing event (T1)
// [2] TS_COOL_MASK      - Mask TS cool threshold crossing event (T2)
// [1] TS_WARM_MASK      - Mask TS warm threshold crossing event (T3)
// [0] TS_HOT_MASK       - Mask TS hot threshold crossing event (T5)

bool BQ25672::getMask3Raw(uint8_t &out)
{
    // Read raw MASK3 register value
    return read8(REG::MASK3, out);
}

bool BQ25672::getMask3(Mask3 &m)
{
    uint8_t v;

    // Read MASK3 register
    if (!getMask3Raw(v))
        return false;

    // Decode individual interrupt mask bits
    m.vbat_otg_low_masked = (v & (1u << 4)) != 0;
    m.ts_cold_masked     = (v & (1u << 3)) != 0;
    m.ts_cool_masked     = (v & (1u << 2)) != 0;
    m.ts_warm_masked     = (v & (1u << 1)) != 0;
    m.ts_hot_masked      = (v & (1u << 0)) != 0;

    return true;
}

bool BQ25672::setMask3(const Mask3 &m)
{
    uint8_t v = 0;

    // Assemble MASK3 register value from structure fields
    if (m.vbat_otg_low_masked) v |= (1u << 4);
    if (m.ts_cold_masked)     v |= (1u << 3);
    if (m.ts_cool_masked)     v |= (1u << 2);
    if (m.ts_warm_masked)     v |= (1u << 1);
    if (m.ts_hot_masked)      v |= (1u << 0);

    return write8(REG::MASK3, v);
}

// Per-bit setters
// masked = true  -> event does NOT generate INT pulse
// masked = false -> event generates INT pulse

bool BQ25672::setVbatOtgLowMask(bool masked)
{
    // Mask/unmask VBATOTG_LOW_FLAG event (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::MASK3, mask, masked ? mask : 0);
}

bool BQ25672::setTsColdMask(bool masked)
{
    // Mask/unmask TS_COLD_FLAG event (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::MASK3, mask, masked ? mask : 0);
}

bool BQ25672::setTsCoolMask(bool masked)
{
    // Mask/unmask TS_COOL_FLAG event (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::MASK3, mask, masked ? mask : 0);
}

bool BQ25672::setTsWarmMask(bool masked)
{
    // Mask/unmask TS_WARM_FLAG event (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::MASK3, mask, masked ? mask : 0);
}

bool BQ25672::setTsHotMask(bool masked)
{
    // Mask/unmask TS_HOT_FLAG event (bit 0)
    const uint8_t mask = (1u << 0);
    return updateBits(REG::MASK3, mask, masked ? mask : 0);
}

// --- FAULT_MASK0 (REG 0x2C) ---
// Interrupt mask register for FAULT_FLAG0-related fault events.
// Mask bit meaning:
//   0 = Fault event generates an INT pulse
//   1 = Fault event does NOT generate an INT pulse (masked)
//
// Masking affects only the INT output; fault flags and fault status registers
// are still updated and can be read over I2C.
//
// [7] IBAT_REG_MASK   - Mask IBAT regulation enter/exit event
// [6] VBUS_OVP_MASK   - Mask VBUS OVP entry event
// [5] VBAT_OVP_MASK   - Mask VBAT OVP entry event
// [4] IBUS_OCP_MASK   - Mask IBUS OCP event
// [3] IBAT_OCP_MASK   - Mask IBAT (discharge) OCP event
// [2] CONV_OCP_MASK   - Mask converter OCP event
// [1] VAC2_OVP_MASK   - Mask VAC2 OVP entry event
// [0] VAC1_OVP_MASK   - Mask VAC1 OVP entry event

bool BQ25672::getFaultMask0Raw(uint8_t &out)
{
    // Read raw FAULT_MASK0 register value
    return read8(REG::FAULT_MASK0, out);
}

bool BQ25672::getFaultMask0(FaultMask0 &m)
{
    uint8_t v;

    // Read FAULT_MASK0 register
    if (!getFaultMask0Raw(v))
        return false;

    // Decode individual fault interrupt mask bits
    m.ibat_reg_masked = (v & (1u << 7)) != 0;
    m.vbus_ovp_masked = (v & (1u << 6)) != 0;
    m.vbat_ovp_masked = (v & (1u << 5)) != 0;
    m.ibus_ocp_masked = (v & (1u << 4)) != 0;
    m.ibat_ocp_masked = (v & (1u << 3)) != 0;
    m.conv_ocp_masked = (v & (1u << 2)) != 0;
    m.vac2_ovp_masked = (v & (1u << 1)) != 0;
    m.vac1_ovp_masked = (v & (1u << 0)) != 0;

    return true;
}

bool BQ25672::setFaultMask0(const FaultMask0 &m)
{
    uint8_t v = 0;

    // Assemble FAULT_MASK0 register value from structure fields
    if (m.ibat_reg_masked) v |= (1u << 7);
    if (m.vbus_ovp_masked) v |= (1u << 6);
    if (m.vbat_ovp_masked) v |= (1u << 5);
    if (m.ibus_ocp_masked) v |= (1u << 4);
    if (m.ibat_ocp_masked) v |= (1u << 3);
    if (m.conv_ocp_masked) v |= (1u << 2);
    if (m.vac2_ovp_masked) v |= (1u << 1);
    if (m.vac1_ovp_masked) v |= (1u << 0);

    return write8(REG::FAULT_MASK0, v);
}

// Per-bit setters
// masked = true  -> fault event does NOT generate INT pulse
// masked = false -> fault event generates INT pulse

bool BQ25672::setIbatRegFaultMask(bool masked)
{
    // Mask/unmask IBAT_REG fault/regulation transition event (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVbusOvpFaultMask(bool masked)
{
    // Mask/unmask VBUS OVP entry event (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVbatOvpFaultMask(bool masked)
{
    // Mask/unmask VBAT OVP entry event (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setIbusOcpFaultMask(bool masked)
{
    // Mask/unmask IBUS OCP event (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setIbatOcpFaultMask(bool masked)
{
    // Mask/unmask IBAT (discharge) OCP event (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setConvOcpFaultMask(bool masked)
{
    // Mask/unmask converter OCP event (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVac2OvpFaultMask(bool masked)
{
    // Mask/unmask VAC2 OVP entry event (bit 1)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

bool BQ25672::setVac1OvpFaultMask(bool masked)
{
    // Mask/unmask VAC1 OVP entry event (bit 0)
    const uint8_t mask = (1u << 0);
    return updateBits(REG::FAULT_MASK0, mask, masked ? mask : 0);
}

// --- FAULT_MASK1 (REG 0x2D) ---
// Interrupt mask register for FAULT_FLAG1-related fault events.
// Mask bit meaning:
//   0 = Fault event generates an INT pulse
//   1 = Fault event does NOT generate an INT pulse (masked)
//
// Masking affects only the INT output; fault flags and fault status registers
// are still updated and can be read over I2C.
//
// [7] VSYS_SHORT_MASK  - Mask VSYS short-circuit fault event
// [6] VSYS_OVP_MASK    - Mask VSYS over-voltage fault event
// [5] OTG_OVP_MASK     - Mask OTG VBUS over-voltage fault event
// [4] OTG_UVP_MASK     - Mask OTG VBUS under-voltage fault event
// [3] Reserved
// [2] TSHUT_MASK       - Mask thermal shutdown fault event
// [1:0] Reserved

bool BQ25672::getFaultMask1Raw(uint8_t &out)
{
    // Read raw FAULT_MASK1 register value
    return read8(REG::FAULT_MASK1, out);
}

bool BQ25672::getFaultMask1(FaultMask1 &m)
{
    uint8_t v;

    // Read FAULT_MASK1 register
    if (!getFaultMask1Raw(v))
        return false;

    // Decode individual fault interrupt mask bits
    m.vsys_short_masked = (v & (1u << 7)) != 0;
    m.vsys_ovp_masked   = (v & (1u << 6)) != 0;
    m.otg_ovp_masked    = (v & (1u << 5)) != 0;
    m.otg_uvp_masked    = (v & (1u << 4)) != 0;
    m.tshut_masked      = (v & (1u << 2)) != 0;

    return true;
}

bool BQ25672::setFaultMask1(const FaultMask1 &m)
{
    // Only bits 7,6,5,4 and 2 are writable; the rest are reserved.
    // Use read-modify-write to preserve reserved bits.
    const uint8_t knownMask =
        (1u << 7) | // VSYS_SHORT_MASK
        (1u << 6) | // VSYS_OVP_MASK
        (1u << 5) | // OTG_OVP_MASK
        (1u << 4) | // OTG_UVP_MASK
        (1u << 2);  // TSHUT_MASK

    uint8_t value = 0;

    // Assemble writable bits from structure fields
    if (m.vsys_short_masked) value |= (1u << 7);
    if (m.vsys_ovp_masked)   value |= (1u << 6);
    if (m.otg_ovp_masked)    value |= (1u << 5);
    if (m.otg_uvp_masked)    value |= (1u << 4);
    if (m.tshut_masked)      value |= (1u << 2);

    return updateBits(REG::FAULT_MASK1, knownMask, value);
}

// Per-bit setters
// masked = true  -> fault event does NOT generate INT pulse
// masked = false -> fault event generates INT pulse

bool BQ25672::setVsysShortFaultMask(bool masked)
{
    // Mask/unmask VSYS short-circuit fault event (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::FAULT_MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setVsysOvpFaultMask(bool masked)
{
    // Mask/unmask VSYS over-voltage fault event (bit 6)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::FAULT_MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setOtgOvpFaultMask(bool masked)
{
    // Mask/unmask OTG VBUS over-voltage fault event (bit 5)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::FAULT_MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setOtgUvpFaultMask(bool masked)
{
    // Mask/unmask OTG VBUS under-voltage fault event (bit 4)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::FAULT_MASK1, mask, masked ? mask : 0);
}

bool BQ25672::setTshutFaultMask(bool masked)
{
    // Mask/unmask thermal shutdown fault event (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::FAULT_MASK1, mask, masked ? mask : 0);
}

// --- ADC configuration ---

// --- ADC_CTRL (REG 0x2E) ---
// ADC operating mode configuration.
// This register controls whether the ADC is enabled, how conversions are performed,
// sampling speed/resolution trade-off, and optional averaging behavior.
//
// [7]   ADC_EN          - ADC enable (1: enabled, 0: disabled)
// [6]   ADC_RATE        - Conversion mode
//                         0: continuous conversions
//                         1: one-shot conversion (triggered when enabled / requested by device logic)
// [5:4] ADC_SAMPLE_1:0  - Sampling speed / effective resolution (device-defined mapping)
// [3]   ADC_AVG         - Averaging mode
//                         0: single conversion result
//                         1: running average enabled
// [2]   ADC_AVG_INIT    - Running average initialization behavior
//                         0: keep existing average accumulator
//                         1: re-initialize average with a new conversion
// [1:0] Reserved        - Reserved bits (must be preserved)

bool BQ25672::getAdcCtrlRaw(uint8_t &out)
{
    // Read raw ADC_CTRL register value
    return read8(REG::ADC_CTRL, out);
}

bool BQ25672::getAdcCtrl(AdcCtrl &a)
{
    uint8_t v;

    // Read ADC_CTRL register
    if (!getAdcCtrlRaw(v))
        return false;

    // Decode ADC configuration fields
    a.adc_enabled              = (v & (1u << 7)) != 0;
    a.rate                     = static_cast<AdcRate>((v >> 6) & 0x01);
    a.sample                   = static_cast<AdcSample>((v >> 4) & 0x03);
    a.running_average          = (v & (1u << 3)) != 0;
    a.avg_init_new_conversion  = (v & (1u << 2)) != 0;

    return true;
}

bool BQ25672::setAdcCtrl(const AdcCtrl &a)
{
    // Only these bits are writable/used by this driver; the rest are reserved.
    // Use read-modify-write to preserve reserved bits.
    const uint8_t knownMask =
        (1u << 7) | // ADC_EN
        (1u << 6) | // ADC_RATE
        (3u << 4) | // ADC_SAMPLE[1:0]
        (1u << 3) | // ADC_AVG
        (1u << 2);  // ADC_AVG_INIT

    uint8_t value = 0;

    // Assemble ADC_CTRL register value from structure fields
    if (a.adc_enabled)
        value |= (1u << 7);

    if (static_cast<uint8_t>(a.rate) & 0x01)
        value |= (1u << 6);

    value |= (static_cast<uint8_t>(a.sample) & 0x03) << 4;

    if (a.running_average)
        value |= (1u << 3);

    if (a.avg_init_new_conversion)
        value |= (1u << 2);

    return updateBits(REG::ADC_CTRL, knownMask, value);
}

bool BQ25672::setAdcEnabled(bool enable)
{
    // Enable/disable ADC block (bit 7)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::ADC_CTRL, mask, enable ? mask : 0);
}

bool BQ25672::setAdcRate(AdcRate rate)
{
    // Select ADC conversion mode: continuous vs one-shot (bit 6)
    const uint8_t mask = (1u << 6);
    const uint8_t val = (static_cast<uint8_t>(rate) & 0x01) ? mask : 0;
    return updateBits(REG::ADC_CTRL, mask, val);
}

bool BQ25672::setAdcSample(AdcSample sample)
{
    // Select ADC sampling speed / effective resolution (bits 5:4)
    const uint8_t mask = (3u << 4);
    const uint8_t val = (static_cast<uint8_t>(sample) & 0x03) << 4;
    return updateBits(REG::ADC_CTRL, mask, val);
}

bool BQ25672::setAdcRunningAverage(bool enable)
{
    // Enable/disable running average mode (bit 3)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::ADC_CTRL, mask, enable ? mask : 0);
}

bool BQ25672::setAdcAvgInitNewConversion(bool enable)
{
    // Control averaging accumulator reset behavior (bit 2)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::ADC_CTRL, mask, enable ? mask : 0);
}

// --- ADC_DIS0 (REG 0x2F) ---
// ADC channel disable control register.
// IMPORTANT: Bit logic is inverted!
//   0 = ADC channel enabled
//   1 = ADC channel disabled
//
// This allows disabling unused ADC channels to reduce power consumption
// and conversion overhead.
//
// [7] IBUS_ADC_DIS  - Disable IBUS current ADC
// [6] IBAT_ADC_DIS  - Disable IBAT current ADC
// [5] VBUS_ADC_DIS  - Disable VBUS voltage ADC
// [4] VBAT_ADC_DIS  - Disable VBAT voltage ADC
// [3] VSYS_ADC_DIS  - Disable VSYS voltage ADC
// [2] TS_ADC_DIS    - Disable TS (NTC) ADC
// [1] TDIE_ADC_DIS  - Disable internal die temperature ADC
// [0] Reserved      - Reserved bit (must be preserved)

bool BQ25672::getAdcDis0Raw(uint8_t &out)
{
    // Read raw ADC_DIS0 register value
    return read8(REG::ADC_DIS0, out);
}

bool BQ25672::getAdcDis0(AdcDis0 &a)
{
    uint8_t v;

    // Read ADC_DIS0 register
    if (!getAdcDis0Raw(v))
        return false;

    // Decode ADC channel disable bits (1 = disabled)
    a.ibus_disabled = (v & (1u << 7)) != 0;
    a.ibat_disabled = (v & (1u << 6)) != 0;
    a.vbus_disabled = (v & (1u << 5)) != 0;
    a.vbat_disabled = (v & (1u << 4)) != 0;
    a.vsys_disabled = (v & (1u << 3)) != 0;
    a.ts_disabled   = (v & (1u << 2)) != 0;
    a.tdie_disabled = (v & (1u << 1)) != 0;

    return true;
}

bool BQ25672::setAdcDis0(const AdcDis0 &a)
{
    // Only bits 7..1 are writable; bit 0 is reserved.
    // Use read-modify-write to preserve reserved bits.
    const uint8_t knownMask =
        (1u << 7) | // IBUS_ADC_DIS
        (1u << 6) | // IBAT_ADC_DIS
        (1u << 5) | // VBUS_ADC_DIS
        (1u << 4) | // VBAT_ADC_DIS
        (1u << 3) | // VSYS_ADC_DIS
        (1u << 2) | // TS_ADC_DIS
        (1u << 1);  // TDIE_ADC_DIS

    uint8_t value = 0;

    // Assemble ADC_DIS0 register value (1 = disabled)
    if (a.ibus_disabled) value |= (1u << 7);
    if (a.ibat_disabled) value |= (1u << 6);
    if (a.vbus_disabled) value |= (1u << 5);
    if (a.vbat_disabled) value |= (1u << 4);
    if (a.vsys_disabled) value |= (1u << 3);
    if (a.ts_disabled)   value |= (1u << 2);
    if (a.tdie_disabled) value |= (1u << 1);

    return updateBits(REG::ADC_DIS0, knownMask, value);
}

bool BQ25672::setIbusAdcEnabled(bool enable)
{
    // Enable/disable IBUS ADC channel (bit 7, inverted logic)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

bool BQ25672::setIbatAdcEnabled(bool enable)
{
    // Enable/disable IBAT ADC channel (bit 6, inverted logic)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

bool BQ25672::setVbusAdcEnabled(bool enable)
{
    // Enable/disable VBUS ADC channel (bit 5, inverted logic)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

bool BQ25672::setVbatAdcEnabled(bool enable)
{
    // Enable/disable VBAT ADC channel (bit 4, inverted logic)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

bool BQ25672::setVsysAdcEnabled(bool enable)
{
    // Enable/disable VSYS ADC channel (bit 3, inverted logic)
    const uint8_t mask = (1u << 3);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

bool BQ25672::setTsAdcEnabled(bool enable)
{
    // Enable/disable TS (NTC) ADC channel (bit 2, inverted logic)
    const uint8_t mask = (1u << 2);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

bool BQ25672::setTdieAdcEnabled(bool enable)
{
    // Enable/disable internal die temperature ADC channel (bit 1, inverted logic)
    const uint8_t mask = (1u << 1);
    return updateBits(REG::ADC_DIS0, mask, enable ? 0 : mask);
}

// --- ADC_DIS1 (REG 0x30) ---
// ADC channel disable control register (additional channels).
// IMPORTANT: Bit logic is inverted!
//   0 = ADC channel enabled
//   1 = ADC channel disabled
//
// This register controls ADC inputs related to D+/D- and VAC pins.
// Reserved bits must be preserved.
//
// [7] DP_ADC_DIS    - Disable D+ (DP) ADC channel
// [6] DM_ADC_DIS    - Disable D- (DM) ADC channel
// [5] VAC2_ADC_DIS  - Disable VAC2 ADC channel
// [4] VAC1_ADC_DIS  - Disable VAC1 ADC channel
// [3:0] Reserved    - Reserved bits (must be preserved)

bool BQ25672::getAdcDis1Raw(uint8_t &out)
{
    // Read raw ADC_DIS1 register value
    return read8(REG::ADC_DIS1, out);
}

bool BQ25672::getAdcDis1(AdcDis1 &a)
{
    uint8_t v;

    // Read ADC_DIS1 register
    if (!getAdcDis1Raw(v))
        return false;

    // Decode ADC channel disable bits (1 = disabled)
    a.dp_disabled   = (v & (1u << 7)) != 0;
    a.dm_disabled   = (v & (1u << 6)) != 0;
    a.vac2_disabled = (v & (1u << 5)) != 0;
    a.vac1_disabled = (v & (1u << 4)) != 0;

    return true;
}

bool BQ25672::setAdcDis1(const AdcDis1 &a)
{
    // Only bits 7..4 are used; bits 3..0 are reserved.
    // Use read-modify-write to preserve reserved bits.
    const uint8_t knownMask =
        (1u << 7) | // DP_ADC_DIS
        (1u << 6) | // DM_ADC_DIS
        (1u << 5) | // VAC2_ADC_DIS
        (1u << 4);  // VAC1_ADC_DIS

    uint8_t value = 0;

    // Assemble ADC_DIS1 register value (1 = disabled)
    if (a.dp_disabled)   value |= (1u << 7);
    if (a.dm_disabled)   value |= (1u << 6);
    if (a.vac2_disabled) value |= (1u << 5);
    if (a.vac1_disabled) value |= (1u << 4);

    return updateBits(REG::ADC_DIS1, knownMask, value);
}

bool BQ25672::setDpAdcEnabled(bool enable)
{
    // Enable/disable D+ (DP) ADC channel (bit 7, inverted logic)
    const uint8_t mask = (1u << 7);
    return updateBits(REG::ADC_DIS1, mask, enable ? 0 : mask);
}

bool BQ25672::setDmAdcEnabled(bool enable)
{
    // Enable/disable D- (DM) ADC channel (bit 6, inverted logic)
    const uint8_t mask = (1u << 6);
    return updateBits(REG::ADC_DIS1, mask, enable ? 0 : mask);
}

bool BQ25672::setVac2AdcEnabled(bool enable)
{
    // Enable/disable VAC2 ADC channel (bit 5, inverted logic)
    const uint8_t mask = (1u << 5);
    return updateBits(REG::ADC_DIS1, mask, enable ? 0 : mask);
}

bool BQ25672::setVac1AdcEnabled(bool enable)
{
    // Enable/disable VAC1 ADC channel (bit 4, inverted logic)
    const uint8_t mask = (1u << 4);
    return updateBits(REG::ADC_DIS1, mask, enable ? 0 : mask);
}

// --- DPDM ---

// --- DPDM_DRIVER (REG 0x47) ---
// D+/D- driver level control.
// This register sets the output drive level (DAC code) applied to the USB D+ and D- lines
// when the device is actively driving DP/DM (e.g., during certain detection/handshake modes).
// Exact voltage levels for each DAC code are defined by the datasheet.
//
// [7:5] DPLUS_DAC_2:0   - D+ output driver level (DAC code)
// [4:2] DMINUS_DAC_2:0  - D- output driver level (DAC code)
// [1:0] Reserved        - Reserved bits (must be preserved)

bool BQ25672::getDpdmDriverRaw(uint8_t &out)
{
    // Read raw DPDM_DRIVER register value
    return read8(REG::DPDM_DRIVER, out);
}

bool BQ25672::getDpdmDriver(DpdmDriver &d)
{
    uint8_t v;

    // Read DPDM_DRIVER register
    if (!getDpdmDriverRaw(v))
        return false;

    // Decode DAC codes for D+ and D-
    d.dp = static_cast<DpDac>((v >> 5) & 0x07);
    d.dm = static_cast<DmDac>((v >> 2) & 0x07);

    return true;
}

bool BQ25672::setDpdmDriver(const DpdmDriver &d)
{
    // Only bits [7:2] are used; bits [1:0] are reserved.
    // Use read-modify-write to preserve reserved bits.
    const uint8_t knownMask =
        (7u << 5) | // DPLUS_DAC[2:0]
        (7u << 2);  // DMINUS_DAC[2:0]

    uint8_t value = 0;

    // Assemble DPDM_DRIVER register value from structure fields
    value |= (static_cast<uint8_t>(d.dp) & 0x07) << 5;
    value |= (static_cast<uint8_t>(d.dm) & 0x07) << 2;

    return updateBits(REG::DPDM_DRIVER, knownMask, value);
}

bool BQ25672::setDplusDac(DpDac dp)
{
    // Set D+ driver DAC code (bits 7:5)
    const uint8_t mask = (7u << 5);
    const uint8_t val = (static_cast<uint8_t>(dp) & 0x07) << 5;
    return updateBits(REG::DPDM_DRIVER, mask, val);
}

bool BQ25672::setDminusDac(DmDac dm)
{
    // Set D- driver DAC code (bits 4:2)
    const uint8_t mask = (7u << 2);
    const uint8_t val = (static_cast<uint8_t>(dm) & 0x07) << 2;
    return updateBits(REG::DPDM_DRIVER, mask, val);
}

// --- Part information ---
// PART_INFO register contains device identification fields:
// - Part number (PN)
// - Device revision (REV)
// Exact bit layout is defined in the datasheet.
//
// This function returns the raw register value; decoding is done elsewhere.

bool BQ25672::getPartInfo(uint8_t &out)
{
    return read8(REG::PART_INFO, out);
}

// --- Measurements ---
//
// All ADC read functions return values already scaled according to the
// datasheet LSB definition, unless explicitly noted otherwise.

// IBUS ADC (1 LSB = 1 mA)
bool BQ25672::readIbus_mA(int16_t &ma)
{
    return read16(REG::IBUS_ADC, ma);
}

// IBAT ADC (1 LSB = 1 mA)
bool BQ25672::readIbat_mA(int16_t &ma)
{
    return read16(REG::IBAT_ADC, ma);
}

// VBUS ADC (1 LSB = 1 mV)
bool BQ25672::readVbus_mV(uint16_t &mv)
{
    return read16(REG::VBUS_ADC, mv);
}

// VAC1 ADC (1 LSB = 1 mV)
bool BQ25672::readVac1_mV(uint16_t &mv)
{
    return read16(REG::VAC1_ADC, mv);
}

// VAC2 ADC (1 LSB = 1 mV)
bool BQ25672::readVac2_mV(uint16_t &mv)
{
    return read16(REG::VAC2_ADC, mv);
}

// VBAT ADC (1 LSB = 1 mV)
bool BQ25672::readVbat_mV(uint16_t &mv)
{
    return read16(REG::VBAT_ADC, mv);
}

// VSYS ADC (1 LSB = 1 mV)
bool BQ25672::readVsys_mV(uint16_t &mv)
{
    return read16(REG::VSYS_ADC, mv);
}

// TS ADC
// Returns the raw ADC value of the TS pin.
// Conversion to temperature depends on the external NTC network
// and JEITA configuration (scaling TBD).
// Returns 0xFFFF on read error.
uint16_t BQ25672::readTsRaw()
{
    uint16_t v;
    if (!read16(REG::TS_ADC, v))
        return 0xFFFF;
    return v;
}

// TDIE ADC
// Returns the raw ADC value of the internal die temperature sensor.
// Conversion to degrees Celsius requires offset and slope values
// from the datasheet (scaling TBD).
// Returns 0xFFFF on read error.
uint16_t BQ25672::readTdieRaw()
{
    uint16_t v;
    if (!read16(REG::TDIE_ADC, v))
        return 0xFFFF;
    return v;
}

// D+ ADC
// Raw ADC reading of the D+ line voltage.
// LSB and interpretation depend on the active DPDM mode.
// Returns 0xFFFF on read error.
uint16_t BQ25672::readDpRaw()
{
    uint16_t v;
    if (!read16(REG::DP_ADC, v))
        return 0xFFFF;
    return v;
}

// D- ADC
// Raw ADC reading of the D- line voltage.
// LSB and interpretation depend on the active DPDM mode.
// Returns 0xFFFF on read error.
uint16_t BQ25672::readDmRaw()
{
    uint16_t v;
    if (!read16(REG::DM_ADC, v))
        return 0xFFFF;
    return v;
}

// --- Low-level I2C access helpers ---

// Reads multiple bytes starting from the given register address.
// Uses a repeated START condition (endTransmission(false)) so the
// register pointer is preserved before the read phase.
//
// Parameters:
// - reg : register address to read from
// - buf : destination buffer
// - len : number of bytes to read
//
// Returns true on success, false on any I2C or length error.
bool BQ25672::readBytes(REG reg, uint8_t *buf, uint8_t len)
{
    // Write register address
    m_wire->beginTransmission(m_addr);
    m_wire->write(static_cast<uint8_t>(reg));

    // Send repeated START (no STOP) to prepare for read
    if (m_wire->endTransmission(false) != 0)
        return false;

    // Request 'len' bytes from the device
    uint8_t got = m_wire->requestFrom(m_addr, len);
    if (got != len)
        return false;

    // Read received bytes into the buffer
    for (uint8_t i = 0; i < len; i++)
    {
        if (!m_wire->available())
            return false;
        buf[i] = static_cast<uint8_t>(m_wire->read());
    }

    return true;
}

// Reads a single 8-bit register value.
// Thin wrapper around readBytes() for convenience.
bool BQ25672::read8(REG reg, uint8_t &out)
{
    return readBytes(reg, &out, 1);
}

// Writes a single 8-bit value to the specified register.
// Issues a STOP condition at the end of the transmission.
//
// Returns true if the I2C transaction completed successfully.
bool BQ25672::write8(REG reg, uint8_t val)
{
    m_wire->beginTransmission(m_addr);
    m_wire->write(static_cast<uint8_t>(reg));
    m_wire->write(val);
    return (m_wire->endTransmission(true) == 0);
}

// --- Register access helpers ---

// Read-modify-write helper.
// Only bits set in 'mask' are affected; other bits are preserved.
// If the computed value is identical to the current register value,
// no write is performed to avoid unnecessary I2C traffic.
//
// Parameters:
// - reg   : target register
// - mask  : bit mask defining which bits may be modified
// - value : new bit values (only bits covered by mask are used)
//
// Returns true on success, false on read or write failure.
bool BQ25672::updateBits(REG reg, uint8_t mask, uint8_t value)
{
    uint8_t cur;
    if (!read8(reg, cur))
        return false;

    uint8_t next = (cur & ~mask) | (value & mask);

    // Skip write if register value would not change
    if (next == cur)
        return true;

    return write8(reg, next);
}

// Reads a 16-bit register pair starting at the MSB register address.
// Register layout is big-endian: MSB at reg_msb, LSB at reg_msb + 1.
//
// Returns true on success, false on I2C error.
bool BQ25672::read16(REG reg_msb, uint16_t &out)
{
    uint8_t b[2];
    if (!readBytes(reg_msb, b, 2))
        return false;

    out = (uint16_t(b[0]) << 8) | b[1];
    return true;
}

// Same as read16(..., uint16_t&), but interprets the 16-bit value as signed 2's complement.
bool BQ25672::read16(REG reg_msb, int16_t &out)
{
    uint16_t u;
    if (!read16(reg_msb, u)) return false;
    out = static_cast<int16_t>(u);
    return true;
}

// Writes a 16-bit value to a register pair starting at the MSB address.
// Data is written in big-endian order (MSB first, then LSB).
//
// Returns true if the I2C transaction completed successfully.
bool BQ25672::write16(REG reg_msb, uint16_t val)
{
    const uint8_t msb = static_cast<uint8_t>((val >> 8) & 0xFF);
    const uint8_t lsb = static_cast<uint8_t>(val & 0xFF);

    m_wire->beginTransmission(m_addr);
    m_wire->write(static_cast<uint8_t>(reg_msb));
    m_wire->write(msb);
    m_wire->write(lsb);
    return (m_wire->endTransmission(true) == 0);
}

// Checks whether the connected device matches BQ25672
// by validating the part number and device revision fields
// in the PART_INFO register.
//
// Expected values (per datasheet):
// - PN  = 0b100
// - REV = 0b001
bool BQ25672::isBQ25672()
{
    uint8_t v;
    if (!getPartInfo(v))
        return false;

    const uint8_t pn  = (v >> 3) & 0x07; // PN_2:0 (bits 5..3)
    const uint8_t rev = v & 0x07;        // DEV_REV_2:0 (bits 2..0)

    return (pn == 0b100) && (rev == 0b001);
}

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS

    // Converts a BQ25672::Error enum value to a human-readable string.
    // This helper is intended for debugging, logging, and diagnostics.
    //
    // The function is conditionally compiled to avoid pulling string
    // literals into memory-constrained builds when not needed.
    const char *BQ25672::errorToString(Error e)
    {
        switch (e)
        {
        case Error::OK:
            return "OK";
        case Error::I2C_READ_FAIL:
            return "I2C read failed";
        case Error::I2C_WRITE_FAIL:
            return "I2C write failed";
        case Error::PART_INFO_READ_FAIL:
            return "PART_INFO read failed";
        case Error::WRONG_PART_NUMBER:
            return "Wrong part number";
        case Error::WRONG_DEVICE_REV:
            return "Wrong device revision";
        case Error::ADC_ENABLE_FAIL:
            return "Enable ADC failed";
        case Error::VBUS_ADC_ENABLE_FAIL:
            return "Enable VBUS ADC failed";
        default:
            return "Unknown error";
        }
    }

    const char *BQ25672::prechargeThresholdToString(PrechargeVbatThreshold t)
    {
        switch (t)
        {
        case PrechargeVbatThreshold::VREG_15_0pct:
            return "15.0% * VREG";
        case PrechargeVbatThreshold::VREG_62_2pct:
            return "62.2% * VREG";
        case PrechargeVbatThreshold::VREG_66_7pct:
            return "66.7% * VREG";
        case PrechargeVbatThreshold::VREG_71_4pct:
            return "71.4% * VREG";
        default:
            // Fallback for undefined or future error codes
            return "Unknown";
        }
    }

    // Converts battery cell count enum to a human-readable string.
    // Intended for debugging, logging, or UI display.
    const char *BQ25672::cellToString(CellCount c)
    {
        switch (c)
        {
        case CellCount::S1:
            return "1S";
        case CellCount::S2:
            return "2S";
        case CellCount::S3:
            return "3S";
        case CellCount::S4:
            return "4S";
        default:
            return "Unknown";
        }
    }

    // Converts recharge deglitch time setting to a human-readable string.
    // Values correspond to the debounce time used before a recharge event
    // is considered valid.
    const char *BQ25672::rechgDeglitchToString(RechargeDeglitch t)
    {
        switch (t)
        {
        case BQ25672::RechargeDeglitch::MS_64:
            return "64 ms";
        case BQ25672::RechargeDeglitch::MS_256:
            return "256 ms";
        case BQ25672::RechargeDeglitch::MS_1024:
            return "1024 ms";
        case BQ25672::RechargeDeglitch::MS_2048:
            return "2048 ms";
        default:
            return "Unknown";
        }
    }

    // Converts top-off timer configuration to a human-readable string.
    // The top-off timer defines how long charging continues after
    // termination current is reached.
    const char *BQ25672::topOffToString(BQ25672::TopOffTimer t)
    {
        switch (t)
        {
        case BQ25672::TopOffTimer::Disabled:
            return "Disabled";
        case BQ25672::TopOffTimer::Min15:
            return "15 min";
        case BQ25672::TopOffTimer::Min30:
            return "30 min";
        case BQ25672::TopOffTimer::Min45:
            return "45 min";
        default:
            return "Unknown";
        }
    }

    // Converts fast charge safety timer setting to a human-readable string.
    // The fast charge timer limits the maximum duration of the fast charge phase.
    const char *BQ25672::fastChgToString(BQ25672::FastChargeTimer t)
    {
        switch (t)
        {
        case BQ25672::FastChargeTimer::Hrs5:
            return "5 hrs";
        case BQ25672::FastChargeTimer::Hrs8:
            return "8 hrs";
        case BQ25672::FastChargeTimer::Hrs12:
            return "12 hrs";
        case BQ25672::FastChargeTimer::Hrs24:
            return "24 hrs";
        default:
            return "Unknown";
        }
    }

    // Converts VAC over-voltage protection threshold setting to a human-readable string.
    // These thresholds define when the VAC input is considered over-voltage.
    const char *BQ25672::vacOvpToString(BQ25672::VacOvpThreshold t)
    {
        switch (t)
        {
        case BQ25672::VacOvpThreshold::V26:
            return "26V";
        case BQ25672::VacOvpThreshold::V22:
            return "22V";
        case BQ25672::VacOvpThreshold::V12:
            return "12V";
        case BQ25672::VacOvpThreshold::V7:
            return "7V";
        default:
            return "Unknown";
        }
    }

    // Converts watchdog timer configuration to a human-readable string.
    // The watchdog timer resets or disables charging if not periodically serviced.
    const char *BQ25672::watchdogToString(BQ25672::WatchdogTimer t)
    {
        switch (t)
        {
        case BQ25672::WatchdogTimer::Disabled:
            return "Disabled";
        case BQ25672::WatchdogTimer::S0_5:
            return "0.5s";
        case BQ25672::WatchdogTimer::S1:
            return "1s";
        case BQ25672::WatchdogTimer::S2:
            return "2s";
        case BQ25672::WatchdogTimer::S20:
            return "20s";
        case BQ25672::WatchdogTimer::S40:
            return "40s";
        case BQ25672::WatchdogTimer::S80:
            return "80s";
        case BQ25672::WatchdogTimer::S160:
            return "160s";
        default:
            return "Unknown";
        }
    }

    // Converts IBAT regulation level in OTG mode to a human-readable string.
    // This setting limits the battery discharge current during OTG operation.
    const char *BQ25672::ibatRegToString(BQ25672::IbatRegOtg r)
    {
        switch (r)
        {
        case BQ25672::IbatRegOtg::A3:
            return "3A";
        case BQ25672::IbatRegOtg::A4:
            return "4A";
        case BQ25672::IbatRegOtg::A5:
            return "5A";
        case BQ25672::IbatRegOtg::Disabled:
            return "Disabled";
        default:
            return "Unknown";
        }
    }

    // Converts VBUS status code to a human-readable string.
    // The status reflects the detected input source or current operating mode.
    const char *BQ25672::vbusStatusToString(BQ25672::VbusStatus s)
    {
        switch (s)
        {
        case BQ25672::VbusStatus::NoInputOrBhotOrBcold:
            return "No input / BHOT / BCOLD (OTG)";
        case BQ25672::VbusStatus::UsbSdp:
            return "USB SDP (500mA)";
        case BQ25672::VbusStatus::UsbCdp:
            return "USB CDP (1.5A)";
        case BQ25672::VbusStatus::UsbDcp:
            return "USB DCP (3.25A)";
        case BQ25672::VbusStatus::Hvdcp_1_5A:
            return "HVDCP (1.5A)";
        case BQ25672::VbusStatus::UnknownAdapter_3A:
            return "Unknown adapter (3A)";
        case BQ25672::VbusStatus::NonStandardAdapter:
            return "Non-standard adapter";
        case BQ25672::VbusStatus::OtgMode:
            return "OTG mode";
        case BQ25672::VbusStatus::NotQualifiedAdapter:
            return "Not qualified adapter";
        case BQ25672::VbusStatus::VbusPowered:
            return "Powered from VBUS";
        case BQ25672::VbusStatus::BackupMode:
            return "Backup mode";
        default:
            return "Reserved/Unknown";
        }
    }

    // Converts charge state machine status to a human-readable string.
    // Reflects the current charging phase reported by the device.
    const char *BQ25672::chargeStatusToString(BQ25672::ChargeStatus s)
    {
        switch (s)
        {
        case BQ25672::ChargeStatus::NotCharging:
            return "Not charging";
        case BQ25672::ChargeStatus::TrickleCharge:
            return "Trickle charge";
        case BQ25672::ChargeStatus::PreCharge:
            return "Pre-charge";
        case BQ25672::ChargeStatus::FastCharge_CC:
            return "Fast charge (CC)";
        case BQ25672::ChargeStatus::TaperCharge_CV:
            return "Taper charge (CV)";
        case BQ25672::ChargeStatus::TopOffActive:
            return "Top-off active";
        case BQ25672::ChargeStatus::TerminationDone:
            return "Charge terminated";
        case BQ25672::ChargeStatus::Reserved5:
            return "Reserved";
        default:
            return "Unknown";
        }
    }

    // Converts ICO (Input Current Optimizer) status to a human-readable string.
    // Indicates the current state of the ICO algorithm.
    const char *BQ25672::icoStatusToString(BQ25672::IcoStatus s)
    {
        switch (s)
        {
        case BQ25672::IcoStatus::Disabled:
            return "Disabled";
        case BQ25672::IcoStatus::OptimizationRunning:
            return "Optimization running";
        case BQ25672::IcoStatus::MaxInputDetected:
            return "Max input detected";
        case BQ25672::IcoStatus::Reserved:
            return "Reserved";
        default:
            return "Unknown";
        }
    }

    // Converts TS temperature range classification to a human-readable string.
    // This reflects the JEITA temperature window currently active.
    const char *BQ25672::tsRangeToString(TsRange r)
    {
        switch (r)
        {
        case TsRange::Normal:
            return "NORMAL";
        case TsRange::Cold:
            return "COLD";
        case TsRange::Cool:
            return "COOL";
        case TsRange::Warm:
            return "WARM";
        case TsRange::Hot:
            return "HOT";
        case TsRange::Invalid:
            return "INVALID";
        default:
            return "UNKNOWN";
        }
    }
#endif

#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API

    // --- Floating-point convenience API ---
    //
    // These helpers wrap the integer-based API and provide values in
    // volts or amperes using single-precision floats.
    // The float API is optional to avoid pulling floating-point code
    // into memory-constrained builds.

    // --- System minimum voltage ---

    bool BQ25672::getMinSystemVoltage_V(float &v)
    {
        uint16_t mv;
        if (!getMinSystemVoltage_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::setMinSystemVoltage_V(float v)
    {
        // Basic sanity checks without using <math.h>
        if (!(v == v))
            return false; // NaN check
        if (v < 0.0f)
            return false;

        uint16_t mv = static_cast<uint16_t>(v * 1000.0f + 0.5f);
        return setMinSystemVoltage_mV(mv);
    }

    // --- Charge voltage limit ---

    bool BQ25672::getChargeVoltageLimit_V(float &v)
    {
        uint16_t mv;
        if (!getChargeVoltageLimit_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::setChargeVoltageLimit_V(float v)
    {
        if (!(v == v))
            return false; // NaN
        if (v < 0.0f)
            return false;

        const uint16_t mv = static_cast<uint16_t>(v * 1000.0f + 0.5f);
        return setChargeVoltageLimit_mV(mv);
    }

    // --- Charge current limit ---

    bool BQ25672::getChargeCurrentLimit_A(float &a)
    {
        uint16_t ma;
        if (!getChargeCurrentLimit_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    bool BQ25672::setChargeCurrentLimit_A(float a)
    {
        if (!(a == a))
            return false; // NaN
        if (a < 0.0f)
            return false;

        const uint16_t ma = static_cast<uint16_t>(a * 1000.0f + 0.5f);
        return setChargeCurrentLimit_mA(ma);
    }

    // --- Input voltage limit ---

    bool BQ25672::getInputVoltageLimit_V(float &v)
    {
        uint16_t mv;
        if (!getInputVoltageLimit_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::setInputVoltageLimit_V(float v)
    {
        if (!(v == v))
            return false; // NaN
        if (v < 0.0f)
            return false;

        const uint16_t mv = static_cast<uint16_t>(v * 1000.0f + 0.5f);
        return setInputVoltageLimit_mV(mv);
    }

    // --- Input current limit ---

    bool BQ25672::getInputCurrentLimit_A(float &a)
    {
        uint16_t ma;
        if (!getInputCurrentLimit_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    bool BQ25672::setInputCurrentLimit_A(float a)
    {
        if (!(a == a))
            return false; // NaN
        if (a < 0.0f)
            return false;

        const uint16_t ma = static_cast<uint16_t>(a * 1000.0f + 0.5f);
        return setInputCurrentLimit_mA(ma);
    }

    // --- Precharge and termination currents (read-only helpers) ---

    bool BQ25672::getPrechargeCurrentLimit_A(float &a)
    {
        uint16_t ma;
        if (!getPrechargeCurrentLimit_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    bool BQ25672::getTerminationCurrent_A(float &a)
    {
        uint16_t ma;
        if (!getTerminationCurrent_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    // --- OTG settings ---

    bool BQ25672::getOtgVoltage_V(float &v)
    {
        uint16_t mv;
        if (!getOtgVoltage_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::setOtgVoltage_V(float v)
    {
        if (!(v == v))
            return false; // NaN
        if (v < 0.0f)
            return false;

        const uint16_t mv = static_cast<uint16_t>(v * 1000.0f + 0.5f);
        return setOtgVoltage_mV(mv);
    }

    bool BQ25672::getOtgCurrentLimit_A(float &a)
    {
        uint16_t ma;
        if (!getOtgCurrentLimit_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    // --- MPPT / ICO helpers ---

    bool BQ25672::getVocPctFactor(float &factor)
    {
        uint16_t permille;
        if (!getVocPct_permille(permille))
            return false;

        factor = static_cast<float>(permille) * 0.001f;
        return true;
    }

    bool BQ25672::getIcoInputCurrentLimit_A(float &a)
    {
        uint16_t ma;
        if (!getIcoInputCurrentLimit_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    // --- ADC measurement helpers (float) ---

    bool BQ25672::readIbus_A(float &a)
    {
        int16_t ma;
        if (!readIbus_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    bool BQ25672::readIbat_A(float &a)
    {
        int16_t ma;
        if (!readIbat_mA(ma))
            return false;

        a = static_cast<float>(ma) * 0.001f;
        return true;
    }

    bool BQ25672::readVbus_V(float &v)
    {
        uint16_t mv;
        if (!readVbus_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::readVac1_V(float &v)
    {
        uint16_t mv;
        if (!readVac1_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::readVac2_V(float &v)
    {
        uint16_t mv;
        if (!readVac2_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::readVbat_V(float &v)
    {
        uint16_t mv;
        if (!readVbat_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

    bool BQ25672::readVsys_V(float &v)
    {
        uint16_t mv;
        if (!readVsys_mV(mv))
            return false;

        v = static_cast<float>(mv) * 0.001f;
        return true;
    }

#endif

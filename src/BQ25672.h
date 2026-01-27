/******************************************************************************
BQ25672.h
BQ25672 Arduino / PlatformIO Library

Author: Piotr Malek
Repository: https://github.com/piotrmalek/BQ25672

Public interface definition for the BQ25672 battery charger library.

License: MIT
******************************************************************************/

#ifndef bq25672_h_
#define bq25672_h_

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

// ===== Compile-time configuration =====

// Optional user configuration file.
// If present, it can override default compile-time settings
// without modifying the library sources.
#if __has_include("BQ25672_config.h")
#include "BQ25672_config.h"
#endif

// Enable floating-point helper API (volts / amps).
// When enabled, additional functions using float values
// are available for easier configuration and reading.
// 0 = disabled (smaller code size, faster on MCUs without FPU)
// 1 = enabled (more user-friendly API)
#ifndef BQ25672_ENABLE_FLOAT_API
#define BQ25672_ENABLE_FLOAT_API 0
#endif

// Enable enum-to-string helper functions.
// Useful for debugging, logging, or serial output.
// 0 = disabled (no string helpers, smaller binary)
// 1 = enabled
#ifndef BQ25672_ENABLE_STRINGS
#define BQ25672_ENABLE_STRINGS 0
#endif

/**
 * @brief Driver class for the TI BQ25672 battery charger IC.
 *
 * Provides a high-level API for configuring and monitoring
 * the BQ25672 via I2C.
 */
class BQ25672
{
public:
    /**
     * @brief Construct a new BQ25672 driver instance.
     *
     * @param wire Reference to the I2C interface to use (default: Wire)
     * @param addr I2C address of the BQ25672 device (default: 0x6B)
     */
    explicit BQ25672(TwoWire &wire = Wire, uint8_t addr = 0x6B)
        : m_wire(&wire), m_addr(addr) {}

    /**
     * @brief Error codes returned by library functions.
     */
    enum class Error : uint8_t
    {
        OK = 0,                ///< Operation completed successfully
        I2C_READ_FAIL,         ///< I2C read transaction failed
        I2C_WRITE_FAIL,        ///< I2C write transaction failed
        PART_INFO_READ_FAIL,   ///< Failed to read device identification registers
        WRONG_PART_NUMBER,     ///< Detected device is not a BQ25672
        WRONG_DEVICE_REV,      ///< Unsupported or unexpected device revision
        ADC_ENABLE_FAIL,       ///< Failed to enable internal ADC
        VBUS_ADC_ENABLE_FAIL   ///< Failed to enable VBUS ADC channel
    };

    /**
     * @brief Battery voltage threshold for exiting precharge mode.
     *
     * The threshold is defined as a percentage of the configured
     * regulation voltage (VREG).
     */
    enum class PrechargeVbatThreshold : uint8_t
    {
        VREG_15_0pct = 0, ///< 15.0% of VREG
        VREG_62_2pct = 1, ///< 62.2% of VREG
        VREG_66_7pct = 2, ///< 66.7% of VREG
        VREG_71_4pct = 3  ///< 71.4% of VREG
    };

    /**
     * @brief Number of series-connected battery cells.
     *
     * Used to configure internal regulation and safety limits.
     */
    enum class CellCount : uint8_t
    {
        S1 = 0, ///< 1-cell (1S) battery pack
        S2 = 1, ///< 2-cell (2S) battery pack
        S3 = 2, ///< 3-cell (3S) battery pack
        S4 = 3  ///< 4-cell (4S) battery pack
    };

    /**
     * @brief Recharge deglitch time configuration.
     *
     * Defines the time that the battery voltage must remain below
     * the recharge threshold before a recharge cycle is restarted.
     * This prevents false recharge triggering due to short voltage dips.
     */
    enum class RechargeDeglitch : uint8_t
    {
        MS_64 = 0,   ///< 64 ms deglitch time
        MS_256 = 1,  ///< 256 ms deglitch time
        MS_1024 = 2, ///< 1024 ms deglitch time (default)
        MS_2048 = 3  ///< 2048 ms deglitch time
    };

    /**
     * @brief Precharge safety timer duration.
     *
     * Limits the maximum time the device is allowed to stay
     * in precharge mode before a safety fault is triggered.
     */
    enum class PrechargeSafetyTimer : uint8_t
    {
        HRS_2 = 0,  ///< 2 hours (default)
        HRS_0_5 = 1 ///< 0.5 hours
    };

    /**
     * @brief Top-off charge timer configuration.
     *
     * Controls the duration of the top-off phase that follows
     * fast charging to fully saturate the battery.
     */
    enum class TopOffTimer : uint8_t
    {
        Disabled = 0, ///< Top-off charging disabled (00b)
        Min15 = 1,    ///< 15 minutes (01b)
        Min30 = 2,    ///< 30 minutes (10b)
        Min45 = 3     ///< 45 minutes (11b)
    };

    /**
     * @brief Fast charge safety timer duration.
     *
     * Sets the maximum allowed duration of the fast charge phase.
     * If the timer expires, charging is terminated for safety reasons.
     */
    enum class FastChargeTimer : uint8_t
    {
        Hrs5 = 0,  ///< 5 hours (00b)
        Hrs8 = 1,  ///< 8 hours (01b)
        Hrs12 = 2, ///< 12 hours (10b, default)
        Hrs24 = 3  ///< 24 hours (11b)
    };

    /**
     * @brief VAC over-voltage protection threshold.
     *
     * Defines the input voltage level at which the charger
     * disables the input to protect the device from over-voltage.
     */
    enum class VacOvpThreshold : uint8_t
    {
        V26 = 0, ///< 26 V (default)
        V22 = 1, ///< 22 V
        V12 = 2, ///< 12 V
        V7 = 3   ///< 7 V
    };

    /**
     * @brief Watchdog timer configuration.
     *
     * Defines the timeout period for the internal watchdog timer.
     * If the watchdog is enabled, the host must periodically reset it
     * to prevent the charger from entering a fault or reset state.
     */
    enum class WatchdogTimer : uint8_t
    {
        Disabled = 0, ///< Watchdog disabled
        S0_5 = 1,     ///< 0.5 seconds
        S1 = 2,       ///< 1 second
        S2 = 3,       ///< 2 seconds
        S20 = 4,      ///< 20 seconds
        S40 = 5,      ///< 40 seconds (default)
        S80 = 6,      ///< 80 seconds
        S160 = 7      ///< 160 seconds
    };

    /**
     * @brief SDRV pin control mode.
     *
     * Controls the behavior of the SDRV pin, allowing the device
     * to enter various low-power or reset-related states.
     */
    enum class SdrvCtrl : uint8_t
    {
        Idle = 0,            ///< No action (00b)
        ShutdownMode = 1,    ///< Enter shutdown mode (01b)
        ShipMode = 2,        ///< Enter ship mode (10b)
        SystemPowerReset = 3 ///< Trigger system power reset (11b)
    };

    /**
     * @brief Switching PWM frequency selection.
     *
     * Selects the internal switching frequency of the charger,
     * affecting efficiency, EMI, and external component requirements.
     */
    enum class PwmFrequency : uint8_t
    {
        MHz1_5 = 0, ///< 1.5 MHz switching frequency
        kHz750 = 1  ///< 750 kHz switching frequency
    };

    /**
     * @brief OTG mode battery current regulation.
     *
     * Defines the battery current limit when operating in OTG mode.
     * Can also be used to disable OTG current regulation.
     */
    enum class IbatRegOtg : uint8_t
    {
        A3 = 0,      ///< 3 A battery current limit
        A4 = 1,      ///< 4 A battery current limit
        A5 = 2,      ///< 5 A battery current limit
        Disabled = 3 ///< OTG current regulation disabled (default)
    };

    /**
     * @brief Open-circuit voltage (VOC) percentage setting.
     *
     * Sets the VOC threshold as a percentage of the regulation voltage.
     * Used internally for charge control and safety mechanisms.
     */
    enum class VocPct : uint8_t
    {
        P0_5625 = 0, ///< 56.25% of VREG
        P0_6250 = 1, ///< 62.50% of VREG
        P0_6875 = 2, ///< 68.75% of VREG
        P0_7500 = 3, ///< 75.00% of VREG
        P0_8125 = 4, ///< 81.25% of VREG
        P0_8750 = 5, ///< 87.50% of VREG (default)
        P0_9375 = 6, ///< 93.75% of VREG
        P1_0000 = 7  ///< 100.00% of VREG
    };

    /**
     * @brief VOC measurement deglitch delay.
     *
     * Defines the delay applied before a VOC (open-circuit voltage)
     * measurement is considered valid after a state change.
     * This helps filter short transients.
     */
    enum class VocDelay : uint8_t
    {
        Ms50 = 0,   ///< 50 ms delay
        Ms300 = 1,  ///< 300 ms delay (default)
        S2 = 2,     ///< 2 seconds delay
        S5 = 3      ///< 5 seconds delay
    };

    /**
     * @brief VOC measurement update rate.
     *
     * Sets how often the VOC measurement is refreshed.
     * Lower rates reduce activity and power consumption.
     */
    enum class VocRate : uint8_t
    {
        S30 = 0,   ///< Update every 30 seconds
        Min2 = 1,  ///< Update every 2 minutes (default)
        Min10 = 2, ///< Update every 10 minutes
        Min30 = 3  ///< Update every 30 minutes
    };

    /**
     * @brief Thermal regulation threshold.
     *
     * Defines the temperature at which the device begins
     * thermal regulation by reducing charge current or power.
     */
    enum class ThermalRegThreshold : uint8_t
    {
        C60 = 0,  ///< 60 °C
        C80 = 1,  ///< 80 °C
        C100 = 2, ///< 100 °C
        C120 = 3  ///< 120 °C (default)
    };

    /**
     * @brief Thermal shutdown threshold.
     *
     * Sets the temperature at which the device performs
     * an immediate thermal shutdown to prevent damage.
     */
    enum class ThermalShutdownThreshold : uint8_t
    {
        C150 = 0, ///< 150 °C (default)
        C130 = 1, ///< 130 °C
        C120 = 2, ///< 120 °C
        C85 = 3   ///< 85 °C
    };

    /**
     * @brief JEITA high-temperature charge voltage setting.
     *
     * Defines how the charge regulation voltage is adjusted
     * when the battery temperature exceeds the JEITA high
     * temperature threshold.
     */
    enum class JeitaVsetHigh : uint8_t
    {
        ChargeSuspend = 0, ///< Suspend charging
        VregMinus800 = 1,  ///< VREG - 800 mV
        VregMinus600 = 2,  ///< VREG - 600 mV
        VregMinus400 = 3,  ///< VREG - 400 mV (default)
        VregMinus300 = 4,  ///< VREG - 300 mV
        VregMinus200 = 5,  ///< VREG - 200 mV
        VregMinus100 = 6,  ///< VREG - 100 mV
        VregUnchanged = 7  ///< VREG unchanged
    };

    /**
     * @brief JEITA high-temperature charge current setting.
     *
     * Defines how the fast charge current (ICHG) is adjusted
     * when the battery temperature exceeds the JEITA high
     * temperature threshold.
     */
    enum class JeitaIsetHigh : uint8_t
    {
        ChargeSuspend = 0, ///< Suspend charging
        Ichg20pct = 1,     ///< 20% of configured ICHG
        Ichg40pct = 2,     ///< 40% of configured ICHG
        IchgUnchanged = 3  ///< ICHG unchanged (default)
    };

    /**
     * @brief JEITA cold-temperature charge current setting.
     *
     * Defines how the fast charge current (ICHG) is adjusted
     * when the battery temperature is below the JEITA cold
     * temperature threshold.
     */
    enum class JeitaIsetCold : uint8_t
    {
        ChargeSuspend = 0, ///< Suspend charging
        Ichg20pct = 1,     ///< 20% of configured ICHG (default)
        Ichg40pct = 2,     ///< 40% of configured ICHG
        IchgUnchanged = 3  ///< ICHG unchanged
    };

    /**
     * @brief TS cool temperature threshold.
     *
     * Defines the thermistor ratio (TS / REGN) at which the battery
     * temperature is considered "cool" according to JEITA.
     * The approximate temperature values depend on the NTC type.
     */
    enum class TsCoolThreshold : uint8_t
    {
        P71_1 = 0, ///< 71.1%  (~5 °C)
        P68_4 = 1, ///< 68.4%  (~10 °C, default)
        P65_5 = 2, ///< 65.5%  (~15 °C)
        P62_4 = 3  ///< 62.4%  (~20 °C)
    };

    /**
     * @brief TS warm temperature threshold.
     *
     * Defines the thermistor ratio (TS / REGN) at which the battery
     * temperature is considered "warm" according to JEITA.
     * The approximate temperature values depend on the NTC type.
     */
    enum class TsWarmThreshold : uint8_t
    {
        P48_4 = 0, ///< 48.4%  (~40 °C)
        P44_8 = 1, ///< 44.8%  (~45 °C, default)
        P41_2 = 2, ///< 41.2%  (~50 °C)
        P37_7 = 3  ///< 37.7%  (~55 °C)
    };

    /**
     * @brief OTG high-temperature threshold.
     *
     * Defines the temperature at which OTG operation
     * is limited or disabled due to high temperature.
     */
    enum class OtgHotThreshold : uint8_t
    {
        C55 = 0,    ///< 55 °C
        C60 = 1,    ///< 60 °C (default)
        C65 = 2,    ///< 65 °C
        Disabled = 3 ///< OTG hot temperature protection disabled
    };

    /**
     * @brief OTG low-temperature threshold.
     *
     * Defines the temperature below which OTG operation
     * is restricted due to low temperature.
     */
    enum class OtgColdThreshold : uint8_t
    {
        Cneg10 = 0, ///< -10 °C (default)
        Cneg20 = 1  ///< -20 °C
    };

    /**
     * @brief Status register group 0.
     *
     * Represents decoded flags from the first status register.
     * These bits indicate input regulation, watchdog state,
     * and power source presence.
     */
    struct Stat0
    {
        bool iindpm_or_iotg = false; ///< Input current limit or OTG current limit active
        bool vindpm_or_votg = false; ///< Input voltage limit or OTG voltage limit active
        bool watchdog_expired = false; ///< Watchdog timer has expired
        bool power_good = false; ///< Power-good indicator
        bool vac2_present = false; ///< VAC2 input present
        bool vac1_present = false; ///< VAC1 input present
        bool vbus_present = false; ///< VBUS input present
    };

    /**
     * @brief Charger operation state.
     *
     * Indicates the current charging phase or overall charge state.
     */
    enum class ChargeStatus : uint8_t
    {
        NotCharging = 0,     ///< Charging disabled or no valid input
        TrickleCharge = 1,   ///< Trickle charging phase
        PreCharge = 2,       ///< Precharge phase
        FastCharge_CC = 3,   ///< Fast charge, constant-current (CC) mode
        TaperCharge_CV = 4,  ///< Taper charge, constant-voltage (CV) mode
        Reserved5 = 5,       ///< Reserved
        TopOffActive = 6,    ///< Top-off charging active
        TerminationDone = 7  ///< Charge terminated successfully
    };

    /**
     * @brief VBUS input and adapter detection status.
     *
     * Describes the detected input source type and
     * its current capability or operating mode.
     */
    enum class VbusStatus : uint8_t
    {
        NoInputOrBhotOrBcold = 0x0, ///< No valid input, battery hot or battery cold
        UsbSdp = 0x1,              ///< USB SDP (500 mA)
        UsbCdp = 0x2,              ///< USB CDP (1.5 A)
        UsbDcp = 0x3,              ///< USB DCP (3.25 A)
        Hvdcp_1_5A = 0x4,          ///< Adjustable High Voltage DCP (HVDCP)
        UnknownAdapter_3A = 0x5,   ///< Unknown adapter, assumed 3 A
        NonStandardAdapter = 0x6,  ///< Non-standard adapter detected
        OtgMode = 0x7,             ///< OTG mode active
        NotQualifiedAdapter = 0x8, ///< Adapter not qualified
        Reserved9 = 0x9,           ///< Reserved
        ReservedA = 0xA,           ///< Reserved
        VbusPowered = 0xB,         ///< Device directly powered from VBUS
        BackupMode = 0xC,          ///< Backup power mode
        ReservedD = 0xD,           ///< Reserved
        ReservedE = 0xE,           ///< Reserved
        ReservedF = 0xF            ///< Reserved
    };

    /**
     * @brief Status register group 1.
     *
     * Represents decoded flags from the second status register,
     * including charging state and BC1.2 detection status.
     */
    struct Stat1
    {
        ChargeStatus chg_status = ChargeStatus::NotCharging; ///< Current charging state
        VbusStatus vbus_status = VbusStatus::NoInputOrBhotOrBcold; ///< Detected VBUS source type
        bool bc12_done = false; ///< BC1.2 detection completed
    };

    /**
     * @brief Status register group 3.
     *
     * Contains various operational and safety-related status flags,
     * including ADC state, system regulation, and safety timer events.
     */
    struct Stat3
    {
        bool acrb2_placed = false; ///< ACRB2 FET placed / active
        bool acrb1_placed = false; ///< ACRB1 FET placed / active
        bool adc_done = false; ///< ADC conversion completed
        bool vsysmin_regulation = false; ///< VSYSMIN regulation active
        bool chg_timer_expired = false; ///< Fast charge safety timer expired
        bool trickle_timer_expired = false; ///< Trickle charge timer expired
        bool precharge_timer_expired = false; ///< Precharge safety timer expired
    };

    /**
     * @brief Status register group 4.
     *
     * Reports battery, thermistor, and OTG-related status conditions.
     */
    struct Stat4
    {
        bool vbat_otg_too_low = false; ///< Battery voltage too low for OTG operation
        bool ts_cold = false; ///< Battery temperature in JEITA cold range
        bool ts_cool = false; ///< Battery temperature in JEITA cool range
        bool ts_warm = false; ///< Battery temperature in JEITA warm range
        bool ts_hot = false; ///< Battery temperature in JEITA hot range
    };

    /**
     * @brief Battery temperature range classification.
     *
     * Derived from TS status bits. Only one range should be active
     * at a time; multiple active bits indicate an invalid state.
     */
    enum class TsRange : uint8_t
    {
        Normal = 0, ///< Temperature within normal operating range
        Cold,       ///< Battery temperature below JEITA cold threshold
        Cool,       ///< Battery temperature in JEITA cool range
        Warm,       ///< Battery temperature in JEITA warm range
        Hot,        ///< Battery temperature above JEITA hot threshold
        Invalid     ///< Multiple TS bits set (should not occur)
    };

    /**
     * @brief Fault register group 0.
     *
     * Indicates input, battery, and converter-related fault conditions.
     */
    struct Fault0
    {
        bool ibat_regulation = false; ///< Battery current regulation active
        bool vbus_ovp = false; ///< VBUS over-voltage protection triggered
        bool vbat_ovp = false; ///< Battery over-voltage protection triggered
        bool ibus_ocp = false; ///< Input bus over-current protection triggered
        bool ibat_ocp = false; ///< Battery over-current protection triggered
        bool conv_ocp = false; ///< Converter over-current protection triggered
        bool vac2_ovp = false; ///< VAC2 over-voltage protection triggered
        bool vac1_ovp = false; ///< VAC1 over-voltage protection triggered
    };

    /**
     * @brief Fault register group 1.
     *
     * Indicates system-level, OTG, and thermal fault conditions.
     */
    struct Fault1
    {
        bool vsys_short = false; ///< VSYS short-circuit detected
        bool vsys_ovp = false; ///< VSYS over-voltage protection triggered
        bool otg_ovp = false; ///< OTG over-voltage protection triggered
        bool otg_uvp = false; ///< OTG under-voltage protection triggered
        bool tshut = false; ///< Thermal shutdown triggered
    };

    /**
     * @brief Input Current Optimizer (ICO) status.
     *
     * Indicates the current state of the ICO algorithm,
     * which dynamically optimizes the input current limit.
     */
    enum class IcoStatus : uint8_t
    {
        Disabled = 0,             ///< ICO disabled
        OptimizationRunning = 1,  ///< ICO optimization in progress
        MaxInputDetected = 2,     ///< Maximum input current detected
        Reserved = 3              ///< Reserved
    };

    /**
     * @brief Status register group 2.
     *
     * Provides additional operational status information,
     * including ICO state, thermal regulation, and detection processes.
     */
    struct Stat2
    {
        IcoStatus ico_status = IcoStatus::Disabled; ///< Input Current Optimizer (ICO) state
        bool thermal_regulation = false; ///< Thermal regulation currently active
        bool dpdm_ongoing = false; ///< DPDM (USB detection) procedure in progress
        bool vbat_present = false; ///< Battery detected / present
    };

    /**
     * @brief Interrupt flag register group 0.
     *
     * Indicates events related to input regulation, watchdog,
     * power-good status, and input presence changes.
     */
    struct Flag0
    {
        bool iindpm = false; ///< Input current DPM event
        bool vindpm = false; ///< Input voltage DPM event
        bool watchdog = false; ///< Watchdog timer event
        bool poor_source = false; ///< Poor power source detected
        bool power_good_change = false; ///< Power-good status changed
        bool vac2_present_change = false; ///< VAC2 presence status changed
        bool vac1_present_change = false; ///< VAC1 presence status changed
        bool vbus_present_change = false; ///< VBUS presence status changed
    };

    /**
     * @brief Interrupt flag register group 1.
     *
     * Indicates events related to charging state,
     * input source detection, and thermal regulation.
     */
    struct Flag1
    {
        bool charge_status_change = false; ///< Charging status changed
        bool ico_status_change = false; ///< ICO status changed
        bool vbus_status_change = false; ///< VBUS status changed
        bool thermal_reg_event = false; ///< Thermal regulation event occurred
        bool vbat_present_change = false; ///< Battery presence status changed
        bool bc12_done_change = false; ///< BC1.2 detection completed event
    };

    /**
     * @brief Interrupt flag register group 2.
     *
     * Indicates timer expirations, ADC completion,
     * and system regulation-related events.
     */
    struct Flag2
    {
        bool dpdm_done = false; ///< DPDM (USB detection) completed
        bool adc_done = false; ///< ADC conversion completed
        bool vsysmin_reg_change = false; ///< VSYSMIN regulation state changed
        bool fast_charge_timer_expired = false; ///< Fast charge timer expired
        bool trickle_timer_expired = false; ///< Trickle charge timer expired
        bool precharge_timer_expired = false; ///< Precharge safety timer expired
        bool topoff_timer_expired = false; ///< Top-off timer expired
    };

    /**
     * @brief Interrupt flag register group 3.
     *
     * Indicates OTG voltage and battery temperature
     * (JEITA) related events.
     */
    struct Flag3
    {
        bool vbat_otg_low = false; ///< Battery voltage too low for OTG
        bool ts_cold = false; ///< TS entered cold range
        bool ts_cool = false; ///< TS entered cool range
        bool ts_warm = false; ///< TS entered warm range
        bool ts_hot = false; ///< TS entered hot range
    };

    /**
     * @brief Fault interrupt flag register group 0.
     *
     * Indicates fault events related to battery, input,
     * and power converter protection mechanisms.
     */
    struct FaultFlag0
    {
        bool ibat_reg = false; ///< Battery current regulation event
        bool vbus_ovp = false; ///< VBUS over-voltage fault
        bool vbat_ovp = false; ///< Battery over-voltage fault
        bool ibus_ocp = false; ///< Input bus over-current fault
        bool ibat_ocp = false; ///< Battery over-current fault
        bool conv_ocp = false; ///< Converter over-current fault
        bool vac2_ovp = false; ///< VAC2 over-voltage fault
        bool vac1_ovp = false; ///< VAC1 over-voltage fault
    };

    /**
     * @brief Fault interrupt flag register group 1.
     *
     * Indicates system-level, OTG-related,
     * and thermal shutdown fault events.
     */
    struct FaultFlag1
    {
        bool vsys_short = false; ///< VSYS short-circuit fault
        bool vsys_ovp = false; ///< VSYS over-voltage fault
        bool otg_ovp = false; ///< OTG over-voltage fault
        bool otg_uvp = false; ///< OTG under-voltage fault
        bool tshut = false; ///< Thermal shutdown fault
    };

    /**
     * @brief Interrupt mask register group 0.
     *
     * Controls masking of input, watchdog,
     * and power-good related interrupt sources.
     *
     * When a mask bit is set, the corresponding interrupt
     * will not trigger an interrupt event.
     */
    struct Mask0
    {
        bool iindpm_masked = false; ///< Mask input current DPM interrupt
        bool vindpm_masked = false; ///< Mask input voltage DPM interrupt
        bool wd_masked = false; ///< Mask watchdog interrupt
        bool poor_source_masked = false; ///< Mask poor source interrupt
        bool pg_masked = false; ///< Mask power-good interrupt
        bool vac2_present_masked = false; ///< Mask VAC2 presence interrupt
        bool vac1_present_masked = false; ///< Mask VAC1 presence interrupt
        bool vbus_present_masked = false; ///< Mask VBUS presence interrupt
    };

    /**
     * @brief Interrupt mask register group 1.
     *
     * Controls masking of charging, ICO,
     * input source detection, and thermal events.
     */
    struct Mask1
    {
        bool chg_masked = false; ///< Mask charging status interrupt
        bool ico_masked = false; ///< Mask ICO status interrupt
        bool vbus_masked = false; ///< Mask VBUS status interrupt
        bool treg_masked = false; ///< Mask thermal regulation interrupt
        bool vbat_present_masked = false; ///< Mask battery presence interrupt
        bool bc12_done_masked = false; ///< Mask BC1.2 completion interrupt
    };

    /**
     * @brief Interrupt mask register group 2.
     *
     * Controls masking of ADC, DPDM,
     * VSYSMIN, and charge timer related events.
     */
    struct Mask2
    {
        bool dpdm_done_masked = false; ///< Mask DPDM completion interrupt
        bool adc_done_masked = false; ///< Mask ADC completion interrupt
        bool vsysmin_masked = false; ///< Mask VSYSMIN regulation interrupt
        bool fast_charge_timer_masked = false; ///< Mask fast charge timer expiration interrupt
        bool trickle_timer_masked = false; ///< Mask trickle charge timer expiration interrupt
        bool precharge_timer_masked = false; ///< Mask precharge timer expiration interrupt
        bool topoff_timer_masked = false; ///< Mask top-off timer expiration interrupt
    };

    /**
     * @brief Interrupt mask register group 3.
     *
     * Controls masking of OTG voltage
     * and JEITA temperature related events.
     */
    struct Mask3
    {
        bool vbat_otg_low_masked = false; ///< Mask OTG low battery voltage interrupt
        bool ts_cold_masked = false; ///< Mask TS cold interrupt
        bool ts_cool_masked = false; ///< Mask TS cool interrupt
        bool ts_warm_masked = false; ///< Mask TS warm interrupt
        bool ts_hot_masked = false; ///< Mask TS hot interrupt
    };

    /**
     * @brief Fault interrupt mask register group 0.
     *
     * Controls masking of battery, input,
     * and converter-related fault interrupts.
     *
     * When a mask bit is set, the corresponding fault
     * will not generate an interrupt.
     */
    struct FaultMask0
    {
        bool ibat_reg_masked = false; ///< Mask battery current regulation fault
        bool vbus_ovp_masked = false; ///< Mask VBUS over-voltage fault
        bool vbat_ovp_masked = false; ///< Mask battery over-voltage fault
        bool ibus_ocp_masked = false; ///< Mask input bus over-current fault
        bool ibat_ocp_masked = false; ///< Mask battery over-current fault
        bool conv_ocp_masked = false; ///< Mask converter over-current fault
        bool vac2_ovp_masked = false; ///< Mask VAC2 over-voltage fault
        bool vac1_ovp_masked = false; ///< Mask VAC1 over-voltage fault
    };

    /**
     * @brief Fault interrupt mask register group 1.
     *
     * Controls masking of system-level, OTG,
     * and thermal shutdown fault interrupts.
     */
    struct FaultMask1
    {
        bool vsys_short_masked = false; ///< Mask VSYS short-circuit fault
        bool vsys_ovp_masked = false; ///< Mask VSYS over-voltage fault
        bool otg_ovp_masked = false; ///< Mask OTG over-voltage fault
        bool otg_uvp_masked = false; ///< Mask OTG under-voltage fault
        bool tshut_masked = false; ///< Mask thermal shutdown fault
    };

    /**
     * @brief ADC conversion rate selection.
     *
     * Selects between continuous conversions
     * and single (one-shot) conversions.
     */
    enum class AdcRate : uint8_t
    {
        Continuous = 0, ///< Continuous ADC conversions
        OneShot = 1     ///< Single conversion on request
    };

    /**
     * @brief ADC effective resolution selection.
     *
     * Higher resolutions improve measurement accuracy
     * at the cost of conversion time and noise sensitivity.
     */
    enum class AdcSample : uint8_t
    {
        Bit15 = 0, ///< 15-bit effective resolution
        Bit14 = 1, ///< 14-bit effective resolution
        Bit13 = 2, ///< 13-bit effective resolution
        Bit12 = 3  ///< 12-bit effective resolution (not recommended)
    };

    /**
     * @brief ADC control configuration.
     *
     * Groups all ADC-related control settings
     * into a single structure.
     */
    struct AdcCtrl
    {
        bool adc_enabled = false; ///< Enable or disable ADC
        AdcRate rate = AdcRate::Continuous; ///< ADC conversion rate
        AdcSample sample = AdcSample::Bit12; ///< ADC resolution setting
        bool running_average = false; ///< Enable running average filtering
        bool avg_init_new_conversion = false; ///< Restart averaging on new conversion
    };

    /**
     * @brief ADC channel disable mask group 0.
     *
     * Allows selective disabling of individual
     * ADC measurement channels.
     */
    struct AdcDis0
    {
        bool ibus_disabled = false; ///< Disable IBUS current measurement
        bool ibat_disabled = false; ///< Disable IBAT current measurement
        bool vbus_disabled = false; ///< Disable VBUS voltage measurement
        bool vbat_disabled = false; ///< Disable VBAT voltage measurement
        bool vsys_disabled = false; ///< Disable VSYS voltage measurement
        bool ts_disabled = false; ///< Disable TS (thermistor) measurement
        bool tdie_disabled = false; ///< Disable die temperature measurement
    };

    /**
     * @brief ADC channel disable mask group 1.
     *
     * Allows selective disabling of additional
     * ADC measurement channels.
     */
    struct AdcDis1
    {
        bool dp_disabled = false; ///< Disable DP measurement
        bool dm_disabled = false; ///< Disable DM measurement
        bool vac2_disabled = false; ///< Disable VAC2 voltage measurement
        bool vac1_disabled = false; ///< Disable VAC1 voltage measurement
    };

    /**
     * @brief DP (D+) DAC output configuration.
     *
     * Controls the voltage level or state driven on the USB D+
     * line during DPDM and adapter detection procedures.
     */
    enum class DpDac : uint8_t
    {
        HiZ = 0,      ///< High-impedance (Hi-Z)
        Zero = 1,     ///< Drive 0 V
        V0_6 = 2,     ///< Drive 0.6 V
        V1_2 = 3,     ///< Drive 1.2 V
        V2_0 = 4,     ///< Drive 2.0 V
        V2_7 = 5,     ///< Drive 2.7 V
        V3_3 = 6,     ///< Drive 3.3 V
        DpDmShort = 7 ///< Short D+ and D- together
    };

    /**
     * @brief DM (D-) DAC output configuration.
     *
     * Controls the voltage level driven on the USB D-
     * line during DPDM and adapter detection procedures.
     */
    enum class DmDac : uint8_t
    {
        HiZ = 0,  ///< High-impedance (Hi-Z)
        Zero = 1, ///< Drive 0 V
        V0_6 = 2, ///< Drive 0.6 V
        V1_2 = 3, ///< Drive 1.2 V
        V2_0 = 4, ///< Drive 2.0 V
        V2_7 = 5, ///< Drive 2.7 V
        V3_3 = 6  ///< Drive 3.3 V
        // 7 reserved
    };

    /**
     * @brief DPDM driver configuration.
     *
     * Groups the DP and DM DAC settings used
     * for USB BC1.2 and adapter detection control.
     */
    struct DpdmDriver
    {
        DpDac dp = DpDac::HiZ; ///< D+ DAC configuration
        DmDac dm = DmDac::HiZ; ///< D- DAC configuration
    };


public:
    /**
     * @brief Initialize the BQ25672 device.
     *
     * Verifies device identity, configures default settings,
     * and optionally enables ADC measurements.
     *
     * @param enable_adc Enable internal ADC measurements
     * @param enable_vbus_adc Enable VBUS ADC channel
     * @return Error code indicating initialization result
     */
    Error begin(bool enable_adc = true, bool enable_vbus_adc = true);

    // --- MIN_SYS_V (REG 0x00) ---
    // Minimal system voltage (VSYSMIN)

    /**
     * @brief Read raw MIN_SYS_V register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getMinSystemVoltageRaw(uint8_t &out);

    /**
     * @brief Read minimum system voltage in millivolts.
     *
     * @param mv Output voltage in mV
     * @return true on success, false on I2C error
     */
    bool getMinSystemVoltage_mV(uint16_t &mv);

    /**
     * @brief Set minimum system voltage in millivolts.
     *
     * Value is internally converted to register format
     * and clamped to the supported range.
     *
     * @param mv Desired minimum system voltage in mV
     * @return true on success, false on I2C error
     */
    bool setMinSystemVoltage_mV(uint16_t mv);

    // --- CHG_VLIM (REG 0x01) ---
    // VREG_10:0: 0 mV offset, 10 mV step, range 3000..18800 mV, clamped low.

    /**
     * @brief Read raw charge voltage limit register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargeVoltageLimitRaw(uint16_t &out);

    /**
     * @brief Read charge voltage limit in millivolts.
     *
     * @param mv Output charge voltage limit in mV
     * @return true on success, false on I2C error
     */
    bool getChargeVoltageLimit_mV(uint16_t &mv);

    /**
     * @brief Set charge voltage limit in millivolts.
     *
     * The value is converted to register format
     * using a 10 mV step size and clamped if needed.
     *
     * @param mv Desired charge voltage limit in mV
     * @return true on success, false on I2C error
     */
    bool setChargeVoltageLimit_mV(uint16_t mv);

    // --- CHG_ILIM (REG 0x03) ---
    // ICHG_8:0: 0 mA offset, 10 mA step, range 50..3000 mA, clamped low.

    /**
     * @brief Read raw charge current limit register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargeCurrentLimitRaw(uint16_t &out);

    /**
     * @brief Read charge current limit in milliamperes.
     *
     * @param ma Output charge current limit in mA
     * @return true on success, false on I2C error
     */
    bool getChargeCurrentLimit_mA(uint16_t &ma);

    /**
     * @brief Set charge current limit in milliamperes.
     *
     * The value is converted to register format
     * using a 10 mA step size and clamped if needed.
     *
     * @param ma Desired charge current limit in mA
     * @return true on success, false on I2C error
     */
    bool setChargeCurrentLimit_mA(uint16_t ma);

    // --- IN_VLIM (REG 0x05) ---
    // VINDPM_7:0: 0 mV offset, 100 mV step, range 3600..22000 mV, clamped low.
    // Note: This register is not reset by REG_RST/WATCHDOG and may change on adapter plug/unplug.

    /**
     * @brief Read raw input voltage limit register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getInputVoltageLimitRaw(uint8_t &out);

    /**
     * @brief Read input voltage limit in millivolts.
     *
     * @param mv Output input voltage limit in mV
     * @return true on success, false on I2C error
     */
    bool getInputVoltageLimit_mV(uint16_t &mv);

    /**
     * @brief Set input voltage limit in millivolts.
     *
     * The value is converted to register format
     * using a 100 mV step size and clamped if needed.
     *
     * @param mv Desired input voltage limit in mV
     * @return true on success, false on I2C error
     */
    bool setInputVoltageLimit_mV(uint16_t mv);

    // --- IN_ILIM (REG 0x06) ---
    // IINDPM_8:0: 0 mA offset, 10 mA step, range 100..3300 mA, clamped low.

    /**
     * @brief Read raw input current limit register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getInputCurrentLimitRaw(uint16_t &out);

    /**
     * @brief Read input current limit in milliamperes.
     *
     * @param ma Output input current limit in mA
     * @return true on success, false on I2C error
     */
    bool getInputCurrentLimit_mA(uint16_t &ma);

    /**
     * @brief Set input current limit in milliamperes.
     *
     * The value is converted to register format
     * using a 10 mA step size and clamped if needed.
     *
     * @param ma Desired input current limit in mA
     * @return true on success, false on I2C error
     */
    bool setInputCurrentLimit_mA(uint16_t ma);

    // --- PRECHG_CTRL (REG 0x08) ---
    // [7:6] VBAT_LOWV_1:0 - Precharge to fast-charge threshold as a ratio of VREG
    // [5:0] IPRECHG_5:0  - Precharge current limit (40 mA step),
    //                     range 40..2000 mA, clamped low.

    /**
     * @brief Read raw PRECHG_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getPrechargeControlRaw(uint8_t &out);

    /**
     * @brief Get precharge-to-fast-charge VBAT threshold.
     *
     * Returns the battery voltage threshold (as a ratio of VREG)
     * at which the charger transitions from precharge
     * to fast charge.
     *
     * @param thr Output threshold setting
     * @return true on success, false on I2C error
     */
    bool getPrechargeVbatThreshold(PrechargeVbatThreshold &thr);

    /**
     * @brief Set precharge-to-fast-charge VBAT threshold.
     *
     * @param thr Desired threshold as a ratio of VREG
     * @return true on success, false on I2C error
     */
    bool setPrechargeVbatThreshold(PrechargeVbatThreshold thr);

    /**
     * @brief Read precharge current limit in milliamperes.
     *
     * @param ma Output precharge current limit in mA
     * @return true on success, false on I2C error
     */
    bool getPrechargeCurrentLimit_mA(uint16_t &ma);

    /**
     * @brief Set precharge current limit in milliamperes.
     *
     * The value is converted to register format
     * using a 40 mA step size and clamped if needed.
     *
     * @param ma Desired precharge current limit in mA
     * @return true on success, false on I2C error
     */
    bool setPrechargeCurrentLimit_mA(uint16_t ma);

    // --- TERM_CTRL (REG 0x09) ---
    // [6]   REG_RST      - Reset registers to default values and reset timers
    // [5]   STOP_WD_CHG  - Watchdog expiration sets EN_CHG = 0 when enabled
    // [4:0] ITERM_4:0    - Termination current (40 mA step),
    //                     range 40..1000 mA, clamped low.

    /**
     * @brief Read raw TERM_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getTerminationControlRaw(uint8_t &out);

    /**
     * @brief Get register reset bit (REG_RST).
     *
     * @param enabled true if REG_RST bit is set
     * @return true on success, false on I2C error
     */
    bool getRegResetBit(bool &enabled);

    /**
     * @brief Trigger a register reset.
     *
     * Writing a logic '1' to REG_RST resets configuration
     * registers to their default values and resets timers.
     * The bit is typically self-clearing.
     *
     * @return true on success, false on I2C error
     */
    bool triggerRegisterReset();

    /**
     * @brief Get STOP_WD_CHG configuration.
     *
     * When enabled, a watchdog expiration will disable charging.
     *
     * @param enabled true if STOP_WD_CHG is enabled
     * @return true on success, false on I2C error
     */
    bool getStopWatchdogCharge(bool &enabled);

    /**
     * @brief Enable or disable STOP_WD_CHG behavior.
     *
     * @param enable true to disable charging on watchdog expiration
     * @return true on success, false on I2C error
     */
    bool setStopWatchdogCharge(bool enable);

    /**
     * @brief Read termination current in milliamperes.
     *
     * @param ma Output termination current in mA
     * @return true on success, false on I2C error
     */
    bool getTerminationCurrent_mA(uint16_t &ma);

    /**
     * @brief Set termination current in milliamperes.
     *
     * The value is converted to register format
     * using a 40 mA step size and clamped if needed.
     *
     * @param ma Desired termination current in mA
     * @return true on success, false on I2C error
     */
    bool setTerminationCurrent_mA(uint16_t ma);

    // --- RECHG_CTRL (REG 0x0A) ---
    // [7:6] CELL_1:0   - Battery cell count (1S..4S)
    // [5:4] TRECHG_1:0 - Battery recharge deglitch time
    // [3:0] VRECHG_3:0 - Recharge threshold offset below VREG
    //                   Range 50..800 mV, offset 50 mV, step 50 mV.

    /**
     * @brief Read raw RECHG_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getRechargeControlRaw(uint8_t &out);

    /**
     * @brief Get configured battery cell count (CELL[7:6]).
     *
     * @param cells Output cell count setting (1S..4S)
     * @return true on success, false on I2C error
     */
    bool getCellCount(CellCount &cells); // [7:6] CELL

    /**
     * @brief Set battery cell count (CELL[7:6]).
     *
     * @param cells Desired cell count setting (1S..4S)
     * @return true on success, false on I2C error
     */
    bool setCellCount(CellCount cells);

    // [5:4] TRECHG

    /**
     * @brief Get recharge deglitch time (TRECHG[5:4]).
     *
     * @param t Output deglitch time setting
     * @return true on success, false on I2C error
     */
    bool getRechargeDeglitch(RechargeDeglitch &t);

    /**
     * @brief Set recharge deglitch time (TRECHG[5:4]).
     *
     * @param t Desired deglitch time setting
     * @return true on success, false on I2C error
     */
    bool setRechargeDeglitch(RechargeDeglitch t);

    // [3:0] VRECHG offset below VREG

    /**
     * @brief Get recharge threshold offset below VREG (VRECHG[3:0]).
     *
     * Returns the offset (in mV) below the regulation voltage (VREG)
     * that determines when a new recharge cycle is started.
     *
     * @param mv Output offset in mV
     * @return true on success, false on I2C error
     */
    bool getRechargeThresholdOffset_mV(uint16_t &mv);

    /**
     * @brief Set recharge threshold offset below VREG (VRECHG[3:0]).
     *
     * The value is converted to register format using 50 mV steps
     * and clamped to the supported range (50..800 mV).
     *
     * @param mv Desired offset in mV (below VREG)
     * @return true on success, false on I2C error
     */
    bool setRechargeThresholdOffset_mV(uint16_t mv);

    // --- VOTG (REG 0x0B) ---
    // VOTG_10:0: 2800 mV offset, 10 mV step, range 2800..22000 mV, clamped high.

    /**
     * @brief Read raw VOTG register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getOtgVoltageRaw(uint16_t &out);

    /**
     * @brief Read OTG output voltage in millivolts.
     *
     * @param mv Output OTG voltage in mV
     * @return true on success, false on I2C error
     */
    bool getOtgVoltage_mV(uint16_t &mv);

    /**
     * @brief Set OTG output voltage in millivolts.
     *
     * The value is converted to register format using a 10 mV step size,
     * with a 2800 mV base offset, and clamped to the supported range.
     *
     * @param mv Desired OTG voltage in mV
     * @return true on success, false on I2C error
     */
    bool setOtgVoltage_mV(uint16_t mv);

    // --- IOTG (REG 0x0D) ---
    // [7]   PRECHG_TMR - Pre-charge safety timer (0: 2 hrs, 1: 0.5 hrs)
    // [6:0] IOTG_6:0   - OTG current limit (40 mA step), range 160..3360 mA, clamped low.

    /**
     * @brief Read raw IOTG register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getIotgControlRaw(uint8_t &out);

    /**
     * @brief Get precharge safety timer setting (PRECHG_TMR, bit 7).
     *
     * @param t Output precharge safety timer setting
     * @return true on success, false on I2C error
     */
    bool getPrechargeSafetyTimer(PrechargeSafetyTimer &t); // Bit 7: PRECHG_TMR

    /**
     * @brief Set precharge safety timer setting (PRECHG_TMR, bit 7).
     *
     * @param t Desired precharge safety timer setting
     * @return true on success, false on I2C error
     */
    bool setPrechargeSafetyTimer(PrechargeSafetyTimer t);

    /**
     * @brief Read OTG current limit in milliamperes (IOTG[6:0]).
     *
     * @param ma Output OTG current limit in mA
     * @return true on success, false on I2C error
     */
    bool getOtgCurrentLimit_mA(uint16_t &ma); // Bits 6:0: IOTG current limit

    /**
     * @brief Set OTG current limit in milliamperes (IOTG[6:0]).
     *
     * The value is converted to register format using 40 mA steps
     * and clamped to the supported range (160..3360 mA).
     *
     * @param ma Desired OTG current limit in mA
     * @return true on success, false on I2C error
     */
    bool setOtgCurrentLimit_mA(uint16_t ma);

    // --- TIMER_CTRL (REG 0x0E) ---
    // [7:6] TOPOFF_TMR_1:0  - Top-off timer control
    // [5]   EN_TRICHG_TMR   - Enable trickle charge timer (fixed 1 hr)
    // [4]   EN_PRECHG_TMR   - Enable pre-charge timer
    // [3]   EN_CHG_TMR      - Enable fast charge timer
    // [2:1] CHG_TMR_1:0     - Fast charge timer setting
    // [0]   TMR2X_EN        - Slow timers by 2X during input DPM or thermal regulation

    /**
     * @brief Read raw TIMER_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getTimerControlRaw(uint8_t &out);

    /**
     * @brief Get top-off timer setting (TOPOFF_TMR[7:6]).
     *
     * @param t Output top-off timer setting
     * @return true on success, false on I2C error
     */
    bool getTopOffTimer(TopOffTimer &t); // [7:6] TOPOFF_TMR

    /**
     * @brief Set top-off timer setting (TOPOFF_TMR[7:6]).
     *
     * @param t Desired top-off timer setting
     * @return true on success, false on I2C error
     */
    bool setTopOffTimer(TopOffTimer t);

    /**
     * @brief Check whether the trickle charge timer is enabled (EN_TRICHG_TMR, bit 5).
     *
     * When enabled, the trickle charge timer has a fixed duration of 1 hour.
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getTrickleChargeTimerEnabled(bool &enabled); // Bit 5: EN_TRICHG_TMR

    /**
     * @brief Enable or disable the trickle charge timer (EN_TRICHG_TMR, bit 5).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setTrickleChargeTimerEnabled(bool enable);

    /**
     * @brief Check whether the precharge timer is enabled (EN_PRECHG_TMR, bit 4).
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getPrechargeTimerEnabled(bool &enabled); // Bit 4: EN_PRECHG_TMR

    /**
     * @brief Enable or disable the precharge timer (EN_PRECHG_TMR, bit 4).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setPrechargeTimerEnabled(bool enable);

    /**
     * @brief Check whether the fast charge timer is enabled (EN_CHG_TMR, bit 3).
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getFastChargeTimerEnabled(bool &enabled); // Bit 3: EN_CHG_TMR

    /**
     * @brief Enable or disable the fast charge timer (EN_CHG_TMR, bit 3).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setFastChargeTimerEnabled(bool enable);

    /**
     * @brief Get fast charge timer duration setting (CHG_TMR[2:1]).
     *
     * @param t Output fast charge timer setting
     * @return true on success, false on I2C error
     */
    bool getFastChargeTimer(FastChargeTimer &t); // [2:1] CHG_TMR

    /**
     * @brief Set fast charge timer duration setting (CHG_TMR[2:1]).
     *
     * @param t Desired fast charge timer setting
     * @return true on success, false on I2C error
     */
    bool setFastChargeTimer(FastChargeTimer t);

    /**
     * @brief Check whether TMR2X mode is enabled (TMR2X_EN, bit 0).
     *
     * When enabled, safety timers are slowed down by 2x while
     * input DPM or thermal regulation is active.
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getTimer2xEnabled(bool &enabled); // Bit 0: TMR2X_EN

    /**
     * @brief Enable or disable TMR2X mode (TMR2X_EN, bit 0).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setTimer2xEnabled(bool enable);

    // --- Charger control ---

    // --- CHG_CTRL0 (REG 0x0F) ---
    // [7] EN_AUTO_IBATDIS - Auto battery discharging during BAT OVP fault
    // [6] FORCE_IBATDIS   - Force battery discharging current
    // [5] EN_CHG          - Charger enable
    // [4] EN_ICO          - Input Current Optimizer enable
    // [3] FORCE_ICO       - Force start ICO (valid only when EN_ICO=1, self-clears)
    // [2] EN_HIZ          - Enable HIZ mode (also reset to 0 when adapter plugged)
    // [1] EN_TERM         - Enable termination
    // [0] (not defined here) - preserved

    /**
     * @brief Read raw CHG_CTRL0 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargerControl0Raw(uint8_t &out);

    /**
     * @brief Get auto battery discharge enable (EN_AUTO_IBATDIS, bit 7).
     *
     * When enabled, the device can automatically discharge the battery
     * during a battery over-voltage protection (BAT OVP) fault condition.
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getAutoIbatDischargeEnabled(bool &enabled);

    /**
     * @brief Enable or disable auto battery discharge during BAT OVP (EN_AUTO_IBATDIS, bit 7).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setAutoIbatDischargeEnabled(bool enable);

    /**
     * @brief Get forced battery discharge state (FORCE_IBATDIS, bit 6).
     *
     * @param enabled true if forced discharge is enabled
     * @return true on success, false on I2C error
     */
    bool getForceIbatDischarge(bool &enabled);

    /**
     * @brief Force battery discharging current on or off (FORCE_IBATDIS, bit 6).
     *
     * @warning Use with care: forcing battery discharge affects system power behavior.
     *
     * @param enable true to force battery discharging current
     * @return true on success, false on I2C error
     */
    bool setForceIbatDischarge(bool enable);

    /**
     * @brief Get charger enable state (EN_CHG, bit 5).
     *
     * @param enabled true if charging is enabled
     * @return true on success, false on I2C error
     */
    bool getChargeEnabled(bool &enabled);

    /**
     * @brief Enable or disable charging (EN_CHG, bit 5).
     *
     * @param enable true to enable charging
     * @return true on success, false on I2C error
     */
    bool setChargeEnabled(bool enable);

    /**
     * @brief Get Input Current Optimizer enable state (EN_ICO, bit 4).
     *
     * @param enabled true if ICO is enabled
     * @return true on success, false on I2C error
     */
    bool getIcoEnabled(bool &enabled);

    /**
     * @brief Enable or disable Input Current Optimizer (EN_ICO, bit 4).
     *
     * @param enable true to enable ICO
     * @return true on success, false on I2C error
     */
    bool setIcoEnabled(bool enable);

    /**
     * @brief Trigger an ICO run (FORCE_ICO, bit 3).
     *
     * Writing a logic '1' requests ICO to start. This bit is self-clearing.
     * ICO start request is valid only when EN_ICO is enabled.
     *
     * @return true on success, false on I2C error
     */
    bool triggerIcoStart(); // FORCE_ICO: can be written 1 to start ICO; returns to 0 after ICO starts.

    /**
     * @brief Trigger an ICO run, with additional internal checks.
     *
     * Intended as a safer helper than triggerIcoStart(), e.g. ensuring
     * ICO is enabled before attempting to start.
     *
     * @return true on success, false on I2C error
     */
    bool triggerIcoStartSafe();

    /**
     * @brief Get HIZ mode enable state (EN_HIZ, bit 2).
     *
     * HIZ (high impedance) disconnects the input path and reduces input draw.
     * Note: This bit may be cleared automatically when an adapter is plugged in.
     *
     * @param enabled true if HIZ mode is enabled
     * @return true on success, false on I2C error
     */
    bool getHizEnabled(bool &enabled);

    /**
     * @brief Enable or disable HIZ mode (EN_HIZ, bit 2).
     *
     * @param enable true to enable HIZ mode
     * @return true on success, false on I2C error
     */
    bool setHizEnabled(bool enable);

    /**
     * @brief Get termination enable state (EN_TERM, bit 1).
     *
     * @param enabled true if termination is enabled
     * @return true on success, false on I2C error
     */
    bool getTerminationEnabled(bool &enabled);

    /**
     * @brief Enable or disable charge termination (EN_TERM, bit 1).
     *
     * @param enable true to enable termination
     * @return true on success, false on I2C error
     */
    bool setTerminationEnabled(bool enable);

    // --- CHG_CTRL1 (REG 0x10) ---
    // [5:4] VAC_OVP_1:0  - VAC OVP thresholds
    // [3]   WD_RST       - I2C watchdog timer reset (self-clearing)
    // [2:0] WATCHDOG_2:0 - Watchdog timer settings
    // [7:6] reserved - preserved

    /**
     * @brief Read raw CHG_CTRL1 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargerControl1Raw(uint8_t &out);

    /**
     * @brief Get VAC over-voltage protection threshold (VAC_OVP[5:4]).
     *
     * @param t Output VAC OVP threshold setting
     * @return true on success, false on I2C error
     */
    bool getVacOvpThreshold(VacOvpThreshold &t); // [5:4] VAC_OVP

    /**
     * @brief Set VAC over-voltage protection threshold (VAC_OVP[5:4]).
     *
     * @param t Desired VAC OVP threshold setting
     * @return true on success, false on I2C error
     */
    bool setVacOvpThreshold(VacOvpThreshold t);

    /**
     * @brief Reset the watchdog timer (WD_RST, bit 3).
     *
     * Writing a logic '1' resets the watchdog timer.
     * This bit is self-clearing.
     *
     * @return true on success, false on I2C error
     */
    bool triggerWatchdogReset(); // [3] WD_RST - write 1 to reset watchdog timer, bit returns to 0 after reset.

    /**
     * @brief Get watchdog timer setting (WATCHDOG[2:0]).
     *
     * @param t Output watchdog timer setting
     * @return true on success, false on I2C error
     */
    bool getWatchdogTimer(WatchdogTimer &t);

    /**
     * @brief Set watchdog timer setting (WATCHDOG[2:0]).
     *
     * @param t Desired watchdog timer setting
     * @return true on success, false on I2C error
     */
    bool setWatchdogTimer(WatchdogTimer t);

    // --- CHG_CTRL2 (REG 0x11) ---
    // [7]   FORCE_INDET    - Force D+/D- detection (self-clearing)
    // [6]   AUTO_INDET_EN  - Automatic D+/D- detection enable on VBUS plug-in
    // [5]   EN_12V         - Enable 12V mode in HVDCP
    // [4]   EN_9V          - Enable 9V mode in HVDCP
    // [3]   HVDCP_EN       - Enable HVDCP handshake
    // [2:1] SDRV_CTRL_1:0  - SFET (ship FET) control
    // [0]   SDRV_DLY       - Delay for SDRV_CTRL action (0: add 10s delay, 1: no delay)

    /**
     * @brief Read raw CHG_CTRL2 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargerControl2Raw(uint8_t &out);

    /**
     * @brief Trigger a manual D+/D- (DPDM) detection cycle (FORCE_INDET, bit 7).
     *
     * Writing a logic '1' forces the device to perform input detection.
     * The bit is self-clearing.
     *
     * @return true on success, false on I2C error
     */
    bool triggerDpDmDetection();                     // [7] FORCE_INDET (write 1 to trigger, then it resets to 0)

    /**
     * @brief Get automatic D+/D- detection enable (AUTO_INDET_EN, bit 6).
     *
     * When enabled, DPDM detection runs automatically on VBUS plug-in.
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getAutoDpDmDetectionEnabled(bool &enabled); // [6] AUTO_INDET_EN

    /**
     * @brief Enable or disable automatic D+/D- detection on VBUS plug-in (AUTO_INDET_EN, bit 6).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setAutoDpDmDetectionEnabled(bool enable);

    /**
     * @brief Get HVDCP 12V mode enable (EN_12V, bit 5).
     *
     * @param enabled true if 12V mode is enabled
     * @return true on success, false on I2C error
     */
    bool getHvdcp12VEnabled(bool &enabled); // [5] EN_12V

    /**
     * @brief Enable or disable HVDCP 12V mode (EN_12V, bit 5).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setHvdcp12VEnabled(bool enable);

    /**
     * @brief Get HVDCP 9V mode enable (EN_9V, bit 4).
     *
     * @param enabled true if 9V mode is enabled
     * @return true on success, false on I2C error
     */
    bool getHvdcp9VEnabled(bool &enabled); // [4] EN_9V

    /**
     * @brief Enable or disable HVDCP 9V mode (EN_9V, bit 4).
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setHvdcp9VEnabled(bool enable);

    /**
     * @brief Get HVDCP handshake enable (HVDCP_EN, bit 3).
     *
     * @param enabled true if HVDCP handshake is enabled
     * @return true on success, false on I2C error
     */
    bool getHvdcpEnabled(bool &enabled); // [3] HVDCP_EN

    /**
     * @brief Enable or disable HVDCP handshake (HVDCP_EN, bit 3).
     *
     * Enables the high-voltage negotiation procedure with supported adapters.
     *
     * @param enable true to enable
     * @return true on success, false on I2C error
     */
    bool setHvdcpEnabled(bool enable);

    /**
     * @brief Get SDRV (ship FET) control mode (SDRV_CTRL[2:1]).
     *
     * @param mode Output SDRV control mode
     * @return true on success, false on I2C error
     */
    bool getSdrvControl(SdrvCtrl &mode); // [2:1] SDRV_CTRL

    /**
     * @brief Set SDRV (ship FET) control mode (SDRV_CTRL[2:1]).
     *
     * @warning Some SDRV modes (e.g. ship mode) can shut down the system
     * and may require external conditions to recover (e.g. power insertion).
     *
     * @param mode Desired SDRV control mode
     * @return true on success, false on I2C error
     */
    bool setSdrvControl(SdrvCtrl mode);

    /**
     * @brief Get SDRV delay configuration (SDRV_DLY, bit 0).
     *
     * @param no_delay true if no additional 10 s delay is applied
     * @return true on success, false on I2C error
     */
    bool getSdrvDelayNo10s(bool &no_delay); // [0] SDRV_DLY

    /**
     * @brief Configure SDRV delay (SDRV_DLY, bit 0).
     *
     * @param no_delay true = do NOT add 10 s delay, false = add 10 s delay
     * @return true on success, false on I2C error
     */
    bool setSdrvDelayNo10s(bool no_delay);  // true = do NOT add 10s delay, false = add 10s delay

    // --- CHG_CTRL3 (REG 0x12) ---
    // [7] DIS_ACDRV    - Force EN_ACDRV1=0 and EN_ACDRV2=0
    // [6] EN_OTG       - OTG enable
    // [5] PFM_OTG_DIS  - Disable PFM in OTG mode (0: enable PFM, 1: disable PFM)
    // [4] PFM_FWD_DIS  - Disable PFM in forward mode (0: enable PFM, 1: disable PFM)
    // [3] WKUP_DLY     - Ship mode wake-up delay (0: 1s, 1: 15ms)
    // [2] DIS_LDO      - Disable BATFET LDO mode in pre-charge stage (0: enable, 1: disable)
    // [1] DIS_OTG_OOA  - Disable OOA in OTG mode (0: enable, 1: disable)
    // [0] DIS_FWD_OOA  - Disable OOA in forward mode (0: enable, 1: disable)

    /**
     * @brief Read raw CHG_CTRL3 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargerControl3Raw(uint8_t &out);

    /**
     * @brief Get ACDRV disable state (DIS_ACDRV, bit 7).
     *
     * When set, EN_ACDRV1 and EN_ACDRV2 are forced low.
     *
     * @param disabled true if ACDRV outputs are disabled
     * @return true on success, false on I2C error
     */
    bool getAcdrvDisabled(bool &disabled);

    /**
     * @brief Disable or enable ACDRV outputs (DIS_ACDRV, bit 7).
     *
     * @param disable true to disable ACDRV outputs
     * @return true on success, false on I2C error
     */
    bool setAcdrvDisabled(bool disable);

    /**
     * @brief Get OTG enable state (EN_OTG, bit 6).
     *
     * @param enabled true if OTG is enabled
     * @return true on success, false on I2C error
     */
    bool getOtgEnabled(bool &enabled);

    /**
     * @brief Enable or disable OTG mode (EN_OTG, bit 6).
     *
     * @param enable true to enable OTG mode
     * @return true on success, false on I2C error
     */
    bool setOtgEnabled(bool enable);

    /**
     * @brief Get PFM disable state in OTG mode (PFM_OTG_DIS, bit 5).
     *
     * @param disabled true if PFM is disabled in OTG mode
     * @return true on success, false on I2C error
     */
    bool getPfmOtgDisabled(bool &disabled);

    /**
     * @brief Disable or enable PFM in OTG mode (PFM_OTG_DIS, bit 5).
     *
     * @param disable true to disable PFM in OTG mode
     * @return true on success, false on I2C error
     */
    bool setPfmOtgDisabled(bool disable);

    /**
     * @brief Get PFM disable state in forward mode (PFM_FWD_DIS, bit 4).
     *
     * @param disabled true if PFM is disabled in forward mode
     * @return true on success, false on I2C error
     */
    bool getPfmForwardDisabled(bool &disabled);

    /**
     * @brief Disable or enable PFM in forward mode (PFM_FWD_DIS, bit 4).
     *
     * @param disable true to disable PFM in forward mode
     * @return true on success, false on I2C error
     */
    bool setPfmForwardDisabled(bool disable);

    /**
     * @brief Get ship-mode wake-up delay selection (WKUP_DLY, bit 3).
     *
     * @param is_15ms true if wake-up delay is 15 ms, false if 1 s
     * @return true on success, false on I2C error
     */
    bool getWakeupDelay15ms(bool &is_15ms); // WKUP_DLY: 0 = 1s (default), 1 = 15ms

    /**
     * @brief Set ship-mode wake-up delay selection (WKUP_DLY, bit 3).
     *
     * @param is_15ms true for 15 ms, false for 1 s
     * @return true on success, false on I2C error
     */
    bool setWakeupDelay15ms(bool is_15ms);

    /**
     * @brief Get BATFET LDO disable state in precharge stage (DIS_LDO, bit 2).
     *
     * @param disabled true if BATFET LDO mode is disabled during precharge
     * @return true on success, false on I2C error
     */
    bool getBatfetLdoDisabled(bool &disabled);

    /**
     * @brief Disable or enable BATFET LDO mode in precharge stage (DIS_LDO, bit 2).
     *
     * @param disable true to disable BATFET LDO mode during precharge
     * @return true on success, false on I2C error
     */
    bool setBatfetLdoDisabled(bool disable);

    /**
     * @brief Get OOA disable state in OTG mode (DIS_OTG_OOA, bit 1).
     *
     * @param disabled true if OOA is disabled in OTG mode
     * @return true on success, false on I2C error
     */
    bool getOoaOtgDisabled(bool &disabled);

    /**
     * @brief Disable or enable OOA in OTG mode (DIS_OTG_OOA, bit 1).
     *
     * @param disable true to disable OOA in OTG mode
     * @return true on success, false on I2C error
     */
    bool setOoaOtgDisabled(bool disable);

    /**
     * @brief Get OOA disable state in forward mode (DIS_FWD_OOA, bit 0).
     *
     * @param disabled true if OOA is disabled in forward mode
     * @return true on success, false on I2C error
     */
    bool getOoaForwardDisabled(bool &disabled);

    /**
     * @brief Disable or enable OOA in forward mode (DIS_FWD_OOA, bit 0).
     *
     * @param disable true to disable OOA in forward mode
     * @return true on success, false on I2C error
     */
    bool setOoaForwardDisabled(bool disable);

    // --- CHG_CTRL4 (REG 0x13) ---
    // [7] EN_ACDRV2        - External ACFET2-RBFET2 gate driver control (may be locked at 0)
    // [6] EN_ACDRV1        - External ACFET1-RBFET1 gate driver control (may be locked at 0)
    // [5] PWM_FREQ         - Switching frequency selection (0: 1.5 MHz, 1: 750 kHz)
    // [4] DIS_STAT         - Disable STAT pin output (0: enable STAT, 1: disable STAT)
    // [3] DIS_VSYS_SHORT   - Disable forward mode VSYS short hiccup protection (0: enable, 1: disable)
    // [2] DIS_VOTG_UVP     - Disable OTG mode VOTG UVP hiccup protection (0: enable, 1: disable)
    // [1] FORCE_VINDPM_DET - Force VINDPM detection (self-clearing)
    // [0] EN_IBUS_OCP      - Enable IBUS_OCP in forward mode

    /**
     * @brief Read raw CHG_CTRL4 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargerControl4Raw(uint8_t &out);

    /**
     * @brief Get external gate driver 2 enable state (EN_ACDRV2, bit 7).
     *
     * Controls the external ACFET2/RBFET2 gate driver output.
     * Note: This bit may be permanently locked to 0 depending on device configuration.
     *
     * @param enabled true if ACDRV2 is enabled
     * @return true on success, false on I2C error
     */
    bool getAcdrv2Enabled(bool &enabled);

    /**
     * @brief Enable or disable external gate driver 2 (EN_ACDRV2, bit 7).
     *
     * @param enable true to enable ACDRV2
     * @return true on success, false on I2C error
     */
    bool setAcdrv2Enabled(bool enable);

    /**
     * @brief Get external gate driver 1 enable state (EN_ACDRV1, bit 6).
     *
     * Controls the external ACFET1/RBFET1 gate driver output.
     * Note: This bit may be permanently locked to 0 depending on device configuration.
     *
     * @param enabled true if ACDRV1 is enabled
     * @return true on success, false on I2C error
     */
    bool getAcdrv1Enabled(bool &enabled);

    /**
     * @brief Enable or disable external gate driver 1 (EN_ACDRV1, bit 6).
     *
     * @param enable true to enable ACDRV1
     * @return true on success, false on I2C error
     */
    bool setAcdrv1Enabled(bool enable);

    /**
     * @brief Get switching PWM frequency selection (PWM_FREQ, bit 5).
     *
     * @param f Output PWM frequency setting
     * @return true on success, false on I2C error
     */
    bool getPwmFrequency(PwmFrequency &f);

    /**
     * @brief Set switching PWM frequency selection (PWM_FREQ, bit 5).
     *
     * Affects efficiency, EMI, and external component requirements.
     *
     * @param f Desired PWM frequency setting
     * @return true on success, false on I2C error
     */
    bool setPwmFrequency(PwmFrequency f);

    /**
     * @brief Get STAT pin disable state (DIS_STAT, bit 4).
     *
     * @param disabled true if STAT pin output is disabled
     * @return true on success, false on I2C error
     */
    bool getStatPinDisabled(bool &disabled);

    /**
     * @brief Disable or enable STAT pin output (DIS_STAT, bit 4).
     *
     * @param disable true to disable STAT pin output
     * @return true on success, false on I2C error
     */
    bool setStatPinDisabled(bool disable);

    /**
     * @brief Get VSYS short hiccup protection disable state (DIS_VSYS_SHORT, bit 3).
     *
     * When disabled is true, the forward mode VSYS short hiccup protection is disabled.
     *
     * @param disabled true if protection is disabled
     * @return true on success, false on I2C error
     */
    bool getVsysShortProtectionDisabled(bool &disabled);

    /**
     * @brief Disable or enable VSYS short hiccup protection (DIS_VSYS_SHORT, bit 3).
     *
     * @warning Disabling short-circuit protection can damage hardware.
     *
     * @param disable true to disable protection
     * @return true on success, false on I2C error
     */
    bool setVsysShortProtectionDisabled(bool disable);

    /**
     * @brief Get VOTG under-voltage hiccup protection disable state (DIS_VOTG_UVP, bit 2).
     *
     * @param disabled true if OTG VOTG UVP hiccup protection is disabled
     * @return true on success, false on I2C error
     */
    bool getVotgUvpProtectionDisabled(bool &disabled);

    /**
     * @brief Disable or enable OTG VOTG UVP hiccup protection (DIS_VOTG_UVP, bit 2).
     *
     * @warning Disabling UVP protection can lead to unstable OTG operation.
     *
     * @param disable true to disable protection
     * @return true on success, false on I2C error
     */
    bool setVotgUvpProtectionDisabled(bool disable);

    /**
     * @brief Trigger VINDPM detection (FORCE_VINDPM_DET, bit 1).
     *
     * Writing a logic '1' forces the device to re-run VINDPM detection.
     * The bit is self-clearing.
     *
     * @return true on success, false on I2C error
     */
    bool triggerVindpmDetection(); // Bit 1: FORCE_VINDPM_DET (write 1 to trigger, then it resets to 0)

    /**
     * @brief Get IBUS over-current protection enable (EN_IBUS_OCP, bit 0).
     *
     * Controls whether IBUS_OCP is active in forward mode.
     *
     * @param enabled true if enabled
     * @return true on success, false on I2C error
     */
    bool getIbusOcpEnabled(bool &enabled);

    /**
     * @brief Enable or disable IBUS over-current protection in forward mode (EN_IBUS_OCP, bit 0).
     *
     * @param enable true to enable IBUS_OCP
     * @return true on success, false on I2C error
     */
    bool setIbusOcpEnabled(bool enable);

    // --- CHG_CTRL5 (REG 0x14) ---
    // [7]   SFET_PRESENT   - Ship FET populated indicator (enables ship-FET related features)
    // [6]   reserved
    // [5]   EN_IBAT        - IBAT discharge current sensing enable
    // [4:3] IBAT_REG_1:0   - Battery discharging current regulation in OTG mode
    // [2]   EN_IINDPM      - Enable internal IINDPM regulation
    // [1]   EN_EXTILIM     - Enable external ILIM_HIZ pin input current regulation
    // [0]   EN_BATOC       - Enable battery discharging current OCP
    //
    // Note: If SFET_PRESENT=0, some ship-FET related bits in other registers may be locked to 0.

    /**
     * @brief Read raw CHG_CTRL5 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getChargerControl5Raw(uint8_t &out);

    /**
     * @brief Get Ship FET populated indicator (SFET_PRESENT, bit 7).
     *
     * When cleared, ship-FET related features may be unavailable
     * and certain control bits in other registers can be locked to 0.
     *
     * @param present true if Ship FET is indicated as present
     * @return true on success, false on I2C error
     */
    bool getShipFetPresent(bool &present); // [7] SFET_PRESENT

    /**
     * @brief Set Ship FET populated indicator (SFET_PRESENT, bit 7).
     *
     * This setting is hardware/board-dependent. In many designs it should
     * match whether the external Ship FET is actually populated.
     *
     * @param present true if Ship FET is present
     * @return true on success, false on I2C error
     */
    bool setShipFetPresent(bool present);

    /**
     * @brief Get IBAT discharge current sensing enable (EN_IBAT, bit 5).
     *
     * Enables current sensing for battery discharge current (IBAT).
     *
     * @param enabled true if IBAT discharge sensing is enabled
     * @return true on success, false on I2C error
     */
    bool getIbatDischargeSensingEnabled(bool &enabled); // [5] EN_IBAT

    /**
     * @brief Enable or disable IBAT discharge current sensing (EN_IBAT, bit 5).
     *
     * @param enable true to enable discharge current sensing
     * @return true on success, false on I2C error
     */
    bool setIbatDischargeSensingEnabled(bool enable);

    /**
     * @brief Get OTG-mode battery discharge current regulation (IBAT_REG[4:3]).
     *
     * @param r Output OTG discharge current regulation setting
     * @return true on success, false on I2C error
     */
    bool getIbatRegulationOtg(IbatRegOtg &r); // [4:3] IBAT_REG

    /**
     * @brief Set OTG-mode battery discharge current regulation (IBAT_REG[4:3]).
     *
     * @param r Desired OTG discharge current regulation setting
     * @return true on success, false on I2C error
     */
    bool setIbatRegulationOtg(IbatRegOtg r);

    /**
     * @brief Get internal IINDPM regulation enable (EN_IINDPM, bit 2).
     *
     * When enabled, the device can regulate input current internally
     * based on the programmed IINDPM limit.
     *
     * @param enabled true if internal IINDPM is enabled
     * @return true on success, false on I2C error
     */
    bool getInternalIindpmEnabled(bool &enabled); // [2] EN_IINDPM

    /**
     * @brief Enable or disable internal IINDPM regulation (EN_IINDPM, bit 2).
     *
     * @param enable true to enable internal IINDPM regulation
     * @return true on success, false on I2C error
     */
    bool setInternalIindpmEnabled(bool enable);

    /**
     * @brief Get external ILIM_HIZ input regulation enable (EN_EXTILIM, bit 1).
     *
     * When enabled, the input current limit can be influenced by the
     * external ILIM_HIZ pin (hardware-dependent behavior).
     *
     * @param enabled true if external ILIM is enabled
     * @return true on success, false on I2C error
     */
    bool getExternalIlimEnabled(bool &enabled); // [1] EN_EXTILIM

    /**
     * @brief Enable or disable external ILIM_HIZ input regulation (EN_EXTILIM, bit 1).
     *
     * @param enable true to enable external ILIM regulation
     * @return true on success, false on I2C error
     */
    bool setExternalIlimEnabled(bool enable);

    /**
     * @brief Get battery discharge over-current protection enable (EN_BATOC, bit 0).
     *
     * Controls OCP for battery discharging current.
     *
     * @param enabled true if battery discharge OCP is enabled
     * @return true on success, false on I2C error
     */
    bool getBatteryDischargeOcpEnabled(bool &enabled); // [0] EN_BATOC

    /**
     * @brief Enable or disable battery discharge over-current protection (EN_BATOC, bit 0).
     *
     * @param enable true to enable battery discharge OCP
     * @return true on success, false on I2C error
     */
    bool setBatteryDischargeOcpEnabled(bool enable);

    // --- MPPT / temperature / NTC ---

    // --- MPPT_CTRL (REG 0x15) ---
    // [7:5] VOC_PCT_2:0  - VINDPM as a percentage of VBUS open-circuit voltage (VOC)
    // [4:3] VOC_DLY_1:0  - Delay before VOC measurement after converter stops switching
    // [2:1] VOC_RATE_1:0 - Interval between VOC measurements
    // [0]   EN_MPPT      - Enable MPPT VOC measurement

    /**
     * @brief Read raw MPPT_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getMpptControlRaw(uint8_t &out);

    // [0] EN_MPPT

    /**
     * @brief Get MPPT VOC measurement enable state (EN_MPPT, bit 0).
     *
     * Enables periodic open-circuit voltage (VOC) measurements used
     * for MPPT-related input voltage regulation behavior.
     *
     * @param enabled true if MPPT VOC measurement is enabled
     * @return true on success, false on I2C error
     */
    bool getMpptEnabled(bool &enabled);

    /**
     * @brief Enable or disable MPPT VOC measurement (EN_MPPT, bit 0).
     *
     * @param enable true to enable MPPT VOC measurement
     * @return true on success, false on I2C error
     */
    bool setMpptEnabled(bool enable);

    // [7:5] VOC_PCT

    /**
     * @brief Get VOC percentage setting (VOC_PCT[7:5]).
     *
     * This setting defines VINDPM as a fraction of the measured
     * open-circuit voltage (VOC) on VBUS.
     *
     * @param p Output VOC percentage selection
     * @return true on success, false on I2C error
     */
    bool getVocPct(VocPct &p);

    /**
     * @brief Set VOC percentage setting (VOC_PCT[7:5]).
     *
     * @param p Desired VOC percentage selection
     * @return true on success, false on I2C error
     */
    bool setVocPct(VocPct p);

    /**
     * @brief Get VOC percentage as permille (‰).
     *
     * Convenience helper that converts the enum selection
     * into a numeric value in permille (0..1000).
     *
     * @param permille Output value in permille (‰)
     * @return true on success, false on I2C error
     */
    bool getVocPct_permille(uint16_t &permille);

    // [4:3] VOC_DLY

    /**
     * @brief Get VOC measurement delay setting (VOC_DLY[4:3]).
     *
     * Defines the delay before VOC is sampled after the converter
     * stops switching.
     *
     * @param d Output VOC delay selection
     * @return true on success, false on I2C error
     */
    bool getVocDelay(VocDelay &d);

    /**
     * @brief Set VOC measurement delay setting (VOC_DLY[4:3]).
     *
     * @param d Desired VOC delay selection
     * @return true on success, false on I2C error
     */
    bool setVocDelay(VocDelay d);

    /**
     * @brief Get VOC delay in milliseconds.
     *
     * Convenience helper that converts the enum selection
     * into a numeric delay value.
     *
     * @param ms Output delay in milliseconds
     * @return true on success, false on I2C error
     */
    bool getVocDelay_ms(uint32_t &ms);

    // [2:1] VOC_RATE

    /**
     * @brief Get VOC measurement interval setting (VOC_RATE[2:1]).
     *
     * Defines how often VOC measurements are performed.
     *
     * @param r Output VOC rate selection
     * @return true on success, false on I2C error
     */
    bool getVocRate(VocRate &r);

    /**
     * @brief Set VOC measurement interval setting (VOC_RATE[2:1]).
     *
     * @param r Desired VOC rate selection
     * @return true on success, false on I2C error
     */
    bool setVocRate(VocRate r);

    /**
     * @brief Get VOC measurement interval in seconds.
     *
     * Convenience helper that converts the enum selection
     * into a numeric interval value.
     *
     * @param s Output interval in seconds
     * @return true on success, false on I2C error
     */
    bool getVocRate_s(uint32_t &s);

    // --- TEMP_CTRL (REG 0x16) ---
    // [7:6] TREG_1:0    - Thermal regulation thresholds
    // [5:4] TSHUT_1:0   - Thermal shutdown thresholds
    // [3]   VBUS_PD_EN  - Enable VBUS pull-down resistor (6k Ohm)
    // [2]   VAC1_PD_EN  - Enable VAC1 pull-down resistor
    // [1]   VAC2_PD_EN  - Enable VAC2 pull-down resistor
    // [0]   reserved    - preserved

    /**
     * @brief Read raw TEMP_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getTemperatureControlRaw(uint8_t &out);

    // [7:6] TREG

    /**
     * @brief Get thermal regulation threshold selection (TREG[7:6]).
     *
     * Determines the temperature at which the device starts thermal regulation
     * by reducing charge current / power to limit die temperature.
     *
     * @param t Output thermal regulation threshold selection
     * @return true on success, false on I2C error
     */
    bool getThermalRegThreshold(ThermalRegThreshold &t);

    /**
     * @brief Set thermal regulation threshold selection (TREG[7:6]).
     *
     * @param t Desired thermal regulation threshold selection
     * @return true on success, false on I2C error
     */
    bool setThermalRegThreshold(ThermalRegThreshold t);

    /**
     * @brief Get thermal regulation threshold in degrees Celsius.
     *
     * Convenience helper that converts the enum selection
     * into a numeric temperature value.
     *
     * @param celsius Output temperature in °C
     * @return true on success, false on I2C error
     */
    bool getThermalRegThreshold_C(uint16_t &celsius);

    // [5:4] TSHUT

    /**
     * @brief Get thermal shutdown threshold selection (TSHUT[5:4]).
     *
     * Determines the temperature at which the device shuts down
     * to protect itself from overheating.
     *
     * @param t Output thermal shutdown threshold selection
     * @return true on success, false on I2C error
     */
    bool getThermalShutdownThreshold(ThermalShutdownThreshold &t);

    /**
     * @brief Set thermal shutdown threshold selection (TSHUT[5:4]).
     *
     * @param t Desired thermal shutdown threshold selection
     * @return true on success, false on I2C error
     */
    bool setThermalShutdownThreshold(ThermalShutdownThreshold t);

    /**
     * @brief Get thermal shutdown threshold in degrees Celsius.
     *
     * Convenience helper that converts the enum selection
     * into a numeric temperature value.
     *
     * @param celsius Output temperature in °C
     * @return true on success, false on I2C error
     */
    bool getThermalShutdownThreshold_C(uint16_t &celsius);

    // [3] VBUS_PD_EN

    /**
     * @brief Get VBUS pull-down resistor enable state (VBUS_PD_EN, bit 3).
     *
     * When enabled, an internal pull-down resistor (approx. 6 kΩ)
     * is applied to VBUS.
     *
     * @param enabled true if VBUS pull-down is enabled
     * @return true on success, false on I2C error
     */
    bool getVbusPullDownEnabled(bool &enabled);

    /**
     * @brief Enable or disable the VBUS pull-down resistor (VBUS_PD_EN, bit 3).
     *
     * @param enable true to enable VBUS pull-down
     * @return true on success, false on I2C error
     */
    bool setVbusPullDownEnabled(bool enable);

    // [2] VAC1_PD_EN

    /**
     * @brief Get VAC1 pull-down resistor enable state (VAC1_PD_EN, bit 2).
     *
     * @param enabled true if VAC1 pull-down is enabled
     * @return true on success, false on I2C error
     */
    bool getVac1PullDownEnabled(bool &enabled);

    /**
     * @brief Enable or disable the VAC1 pull-down resistor (VAC1_PD_EN, bit 2).
     *
     * @param enable true to enable VAC1 pull-down
     * @return true on success, false on I2C error
     */
    bool setVac1PullDownEnabled(bool enable);

    // [1] VAC2_PD_EN

    /**
     * @brief Get VAC2 pull-down resistor enable state (VAC2_PD_EN, bit 1).
     *
     * @param enabled true if VAC2 pull-down is enabled
     * @return true on success, false on I2C error
     */
    bool getVac2PullDownEnabled(bool &enabled);

    /**
     * @brief Enable or disable the VAC2 pull-down resistor (VAC2_PD_EN, bit 1).
     *
     * @param enable true to enable VAC2 pull-down
     * @return true on success, false on I2C error
     */
    bool setVac2PullDownEnabled(bool enable);

    // --- NTC_CTRL0 (REG 0x17) ---
    // [7:5] JEITA_VSET_2:0   - JEITA high temp (TWARN–THOT) charge voltage setting
    // [4:3] JEITA_ISETH_1:0  - JEITA high temp (TWARN–THOT) charge current setting
    // [2:1] JEITA_ISETC_1:0  - JEITA low temp (TCOLD–TCOOL) charge current setting
    // [0]   reserved         - preserved

    /**
     * @brief Read raw NTC_CTRL0 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getNtcControl0Raw(uint8_t &out);

    // [7:5] JEITA_VSET

    /**
     * @brief Get JEITA high-temperature charge voltage setting (JEITA_VSET[7:5]).
     *
     * Applies when battery temperature is in the high JEITA range (TWARN–THOT).
     *
     * @param v Output JEITA high-temperature voltage setting
     * @return true on success, false on I2C error
     */
    bool getJeitaVsetHigh(JeitaVsetHigh &v);

    /**
     * @brief Set JEITA high-temperature charge voltage setting (JEITA_VSET[7:5]).
     *
     * @param v Desired JEITA high-temperature voltage setting
     * @return true on success, false on I2C error
     */
    bool setJeitaVsetHigh(JeitaVsetHigh v);

    // [4:3] JEITA_ISETH

    /**
     * @brief Get JEITA high-temperature charge current setting (JEITA_ISETH[4:3]).
     *
     * Applies when battery temperature is in the high JEITA range (TWARN–THOT).
     *
     * @param i Output JEITA high-temperature current setting
     * @return true on success, false on I2C error
     */
    bool getJeitaIsetHigh(JeitaIsetHigh &i);

    /**
     * @brief Set JEITA high-temperature charge current setting (JEITA_ISETH[4:3]).
     *
     * @param i Desired JEITA high-temperature current setting
     * @return true on success, false on I2C error
     */
    bool setJeitaIsetHigh(JeitaIsetHigh i);

    // [2:1] JEITA_ISETC

    /**
     * @brief Get JEITA cold-temperature charge current setting (JEITA_ISETC[2:1]).
     *
     * Applies when battery temperature is in the low JEITA range (TCOLD–TCOOL).
     *
     * @param i Output JEITA cold-temperature current setting
     * @return true on success, false on I2C error
     */
    bool getJeitaIsetCold(JeitaIsetCold &i);

    /**
     * @brief Set JEITA cold-temperature charge current setting (JEITA_ISETC[2:1]).
     *
     * @param i Desired JEITA cold-temperature current setting
     * @return true on success, false on I2C error
     */
    bool setJeitaIsetCold(JeitaIsetCold i);

    // --- NTC_CTRL1 (REG 0x18) ---
    // [7:6] TS_COOL_1:0 - JEITA VT2 rising threshold (%REGN), approx temp depends on NTC network
    // [5:4] TS_WARM_1:0 - JEITA VT3 falling threshold (%REGN), approx temp depends on NTC network
    // [3:2] BHOT_1:0    - OTG mode TS HOT temperature threshold
    // [1]   BCOLD       - OTG mode TS COLD temperature threshold
    // [0]   TS_IGNORE   - Ignore TS feedback (TS always considered good)

    /**
     * @brief Read raw NTC_CTRL1 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getNtcControl1Raw(uint8_t &out);

    // [7:6] TS_COOL

    /**
     * @brief Get TS cool threshold selection (TS_COOL[7:6]).
     *
     * Defines the JEITA VT2 rising threshold as a percentage of REGN.
     * The approximate temperature depends on the external NTC network.
     *
     * @param t Output TS cool threshold selection
     * @return true on success, false on I2C error
     */
    bool getTsCoolThreshold(TsCoolThreshold &t);

    /**
     * @brief Set TS cool threshold selection (TS_COOL[7:6]).
     *
     * @param t Desired TS cool threshold selection
     * @return true on success, false on I2C error
     */
    bool setTsCoolThreshold(TsCoolThreshold t);

    /**
     * @brief Get approximate TS cool threshold temperature in °C.
     *
     * Convenience helper returning an approximate temperature based on
     * datasheet notes. The actual temperature depends on the NTC type,
     * bias resistors, and board design.
     *
     * @param celsius Output approximate temperature in °C
     * @return true on success, false on I2C error
     */
    bool getTsCoolApprox_C(int16_t &celsius);

    // [5:4] TS_WARM

    /**
     * @brief Get TS warm threshold selection (TS_WARM[5:4]).
     *
     * Defines the JEITA VT3 falling threshold as a percentage of REGN.
     * The approximate temperature depends on the external NTC network.
     *
     * @param t Output TS warm threshold selection
     * @return true on success, false on I2C error
     */
    bool getTsWarmThreshold(TsWarmThreshold &t);

    /**
     * @brief Set TS warm threshold selection (TS_WARM[5:4]).
     *
     * @param t Desired TS warm threshold selection
     * @return true on success, false on I2C error
     */
    bool setTsWarmThreshold(TsWarmThreshold t);

    /**
     * @brief Get approximate TS warm threshold temperature in °C.
     *
     * Convenience helper returning an approximate temperature based on
     * datasheet notes. The actual temperature depends on the NTC type,
     * bias resistors, and board design.
     *
     * @param celsius Output approximate temperature in °C
     * @return true on success, false on I2C error
     */
    bool getTsWarmApprox_C(int16_t &celsius);

    // [3:2] BHOT

    /**
     * @brief Get OTG hot temperature threshold selection (BHOT[3:2]).
     *
     * Defines the TS HOT threshold used in OTG mode.
     *
     * @param t Output OTG hot threshold selection
     * @return true on success, false on I2C error
     */
    bool getOtgHotThreshold(OtgHotThreshold &t);

    /**
     * @brief Set OTG hot temperature threshold selection (BHOT[3:2]).
     *
     * @param t Desired OTG hot threshold selection
     * @return true on success, false on I2C error
     */
    bool setOtgHotThreshold(OtgHotThreshold t);

    /**
     * @brief Get OTG hot threshold as an approximate temperature in °C.
     *
     * Convenience helper that maps the enum selection to a numeric temperature.
     * If the feature is disabled, the @p disabled flag is set accordingly.
     *
     * @param celsius Output temperature in °C (approximate)
     * @param disabled true if OTG hot threshold protection is disabled
     * @return true on success, false on I2C error
     */
    bool getOtgHotThreshold_C(int16_t &celsius, bool &disabled);

    // [1] BCOLD

    /**
     * @brief Get OTG cold temperature threshold selection (BCOLD, bit 1).
     *
     * Defines the TS COLD threshold used in OTG mode.
     *
     * @param t Output OTG cold threshold selection
     * @return true on success, false on I2C error
     */
    bool getOtgColdThreshold(OtgColdThreshold &t);

    /**
     * @brief Set OTG cold temperature threshold selection (BCOLD, bit 1).
     *
     * @param t Desired OTG cold threshold selection
     * @return true on success, false on I2C error
     */
    bool setOtgColdThreshold(OtgColdThreshold t);

    // [0] TS_IGNORE

    /**
     * @brief Get TS ignore enable state (TS_IGNORE, bit 0).
     *
     * When enabled, TS feedback is ignored and the thermistor input
     * is always considered valid ("good").
     *
     * @warning Ignoring TS feedback disables an important battery safety mechanism.
     *
     * @param enabled true if TS feedback is ignored
     * @return true on success, false on I2C error
     */
    bool getTsIgnoreEnabled(bool &enabled);

    /**
     * @brief Enable or disable TS ignore mode (TS_IGNORE, bit 0).
     *
     * @warning Enabling TS ignore can allow charging outside safe temperature limits.
     *
     * @param enable true to ignore TS feedback
     * @return true on success, false on I2C error
     */
    bool setTsIgnoreEnabled(bool enable);

    // --- ICO_ILIM (REG 0x19) ---
    // ICO_ILIM_8:0 (read-only): Input current limit obtained from ICO or ILIM_HIZ pin setting
    // 0 mA offset, 10 mA step, range 100..3300 mA, clamped low.

    /**
     * @brief Read ICO/ILIM-derived input current limit in milliamperes.
     *
     * Returns the effective input current limit determined by the
     * Input Current Optimizer (ICO) algorithm or the external ILIM_HIZ pin.
     * This value is read-only.
     *
     * @param ma Output current limit in mA
     * @return true on success, false on I2C error
     */
    bool getIcoInputCurrentLimit_mA(uint16_t &ma);

    // --- Status registers ---

    // --- STAT0 (REG 0x1B) ---
    // [7] IINDPM_STAT        - In IINDPM regulation (forward) / IOTG regulation (OTG)
    // [6] VINDPM_STAT        - In VINDPM regulation (forward) / VOTG regulation (OTG)
    // [5] WD_STAT            - Watchdog timer expired
    // [4] reserved
    // [3] PG_STAT            - Power good
    // [2] AC2_PRESENT_STAT   - VAC2 present
    // [1] AC1_PRESENT_STAT   - VAC1 present
    // [0] VBUS_PRESENT_STAT  - VBUS present

    /**
     * @brief Read raw STAT0 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getStatus0Raw(uint8_t &out);

    /**
     * @brief Read and decode STAT0 into a structured representation.
     *
     * Populates the provided Stat0 structure with decoded bit fields.
     *
     * @param s Output decoded status structure
     * @return true on success, false on I2C error
     */
    bool getStatus0(Stat0 &s);

    // --- STAT1 (REG 0x1C) ---
    // [7:5] CHG_STAT_2:0     - Charge status
    // [4:1] VBUS_STAT_3:0    - VBUS status
    // [0]   BC1_2_DONE_STAT  - BC1.2 / non-standard detection done

    /**
     * @brief Read raw STAT1 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getStatus1Raw(uint8_t &out);

    /**
     * @brief Read and decode STAT1 into a structured representation.
     *
     * Populates the provided Stat1 structure with decoded charge state,
     * VBUS status, and BC1.2 detection completion flag.
     *
     * @param s Output decoded status structure
     * @return true on success, false on I2C error
     */
    bool getStatus1(Stat1 &s);

    // --- STAT2 (REG 0x1D) ---
    // [7:6] ICO_STAT_1:0        - ICO status
    // [5:3] reserved
    // [2]   TREG_STAT           - Thermal regulation active
    // [1]   DPDM_STAT           - D+/D- detection ongoing
    // [0]   VBAT_PRESENT_STAT   - Battery present (VBAT > VBAT_UVLOZ)

    /**
     * @brief Read raw STAT2 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getStatus2Raw(uint8_t &out);

    /**
     * @brief Read and decode STAT2 into a structured representation.
     *
     * Populates the provided Stat2 structure with ICO state,
     * thermal regulation, DPDM activity, and battery presence.
     *
     * @param s Output decoded status structure
     * @return true on success, false on I2C error
     */
    bool getStatus2(Stat2 &s);

    // --- STAT3 (REG 0x1E) ---
    // [7] ACRB2_STAT        - ACFET2-RBFET2 placed
    // [6] ACRB1_STAT        - ACFET1-RBFET1 placed
    // [5] ADC_DONE_STAT     - ADC conversion complete (one-shot mode only)
    // [4] VSYS_STAT         - VSYSMIN regulation active (VBAT < VSYSMIN)
    // [3] CHG_TMR_STAT      - Fast charge safety timer expired
    // [2] TRICHG_TMR_STAT   - Trickle charge safety timer expired
    // [1] PRECHG_TMR_STAT   - Pre-charge safety timer expired
    // [0] reserved

    /**
     * @brief Read raw STAT3 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getStatus3Raw(uint8_t &out);

    /**
     * @brief Read and decode STAT3 into a structured representation.
     *
     * Populates the provided Stat3 structure with decoded flags
     * including ADC completion, VSYSMIN regulation, and timer expirations.
     *
     * @param s Output decoded status structure
     * @return true on success, false on I2C error
     */
    bool getStatus3(Stat3 &s);

    // --- STAT4 (REG 0x1F) ---
    // [7:5] reserved
    // [4] VBATOTG_LOW_STAT - Battery too low to enable OTG
    // [3] TS_COLD_STAT     - TS in cold range
    // [2] TS_COOL_STAT     - TS in cool range
    // [1] TS_WARM_STAT     - TS in warm range
    // [0] TS_HOT_STAT      - TS in hot range

    /**
     * @brief Read raw STAT4 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getStatus4Raw(uint8_t &out);

    /**
     * @brief Read and decode STAT4 into a structured representation.
     *
     * Populates the provided Stat4 structure with decoded OTG low-battery
     * and TS (thermistor / JEITA range) status flags.
     *
     * @param s Output decoded status structure
     * @return true on success, false on I2C error
     */
    bool getStatus4(Stat4 &s);

    /**
     * @brief Convert STAT4 TS bits into a single temperature range classification.
     *
     * Convenience helper that maps the TS flags from Stat4 into a TsRange enum.
     * If multiple TS bits are set at the same time, TsRange::Invalid is returned.
     *
     * @param s Decoded STAT4 structure
     * @return TS temperature range classification
     */
    TsRange getTsRangeFromStat4(const Stat4 &s);

    // --- Fault status ---

    // --- FAULT0 (REG 0x20) ---
    // [7] IBAT_REG_STAT   - Battery discharging current regulation active
    // [6] VBUS_OVP_STAT   - VBUS over-voltage protection active
    // [5] VBAT_OVP_STAT   - VBAT over-voltage protection active
    // [4] IBUS_OCP_STAT   - IBUS over-current protection active
    // [3] IBAT_OCP_STAT   - IBAT over-current protection active
    // [2] CONV_OCP_STAT   - Converter over-current protection active
    // [1] VAC2_OVP_STAT   - VAC2 over-voltage protection active
    // [0] VAC1_OVP_STAT   - VAC1 over-voltage protection active

    /**
     * @brief Read raw FAULT0 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFault0Raw(uint8_t &out);

    /**
     * @brief Read and decode FAULT0 into a structured representation.
     *
     * Populates the provided Fault0 structure with decoded protection states.
     *
     * @param f Output decoded fault structure
     * @return true on success, false on I2C error
     */
    bool getFault0(Fault0 &f);

    /**
     * @brief Check if any FAULT0 protection is currently active.
     *
     * @param f Decoded FAULT0 structure
     * @return true if at least one FAULT0 bit is active, otherwise false
     */
    bool anyFault0Active(const Fault0 &f);

    // --- FAULT1 (REG 0x21) ---
    // [7] VSYS_SHORT_STAT  - VSYS short circuit protection active
    // [6] VSYS_OVP_STAT    - VSYS over-voltage protection active
    // [5] OTG_OVP_STAT     - OTG over-voltage protection active
    // [4] OTG_UVP_STAT     - OTG under-voltage protection active
    // [3] reserved
    // [2] TSHUT_STAT       - Thermal shutdown protection active
    // [1:0] reserved

    /**
     * @brief Read raw FAULT1 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFault1Raw(uint8_t &out);

    /**
     * @brief Read and decode FAULT1 into a structured representation.
     *
     * Populates the provided Fault1 structure with decoded protection states.
     *
     * @param f Output decoded fault structure
     * @return true on success, false on I2C error
     */
    bool getFault1(Fault1 &f);

    /**
     * @brief Check if any FAULT1 protection is currently active.
     *
     * @param f Decoded FAULT1 structure
     * @return true if at least one FAULT1 bit is active, otherwise false
     */
    bool anyFault1Active(const Fault1 &f);

    // --- Charger flags ---

    // --- FLAG0 (REG 0x22) ---
    // [7] IINDPM_FLAG        - IINDPM/IOTG rising edge detected
    // [6] VINDPM_FLAG        - VINDPM/VOTG rising edge detected
    // [5] WD_FLAG            - Watchdog timer rising edge detected
    // [4] POORSRC_FLAG       - Poor source status rising edge detected
    // [3] PG_FLAG            - Any change in PG_STAT detected
    // [2] AC2_PRESENT_FLAG   - VAC2 present status changed
    // [1] AC1_PRESENT_FLAG   - VAC1 present status changed
    // [0] VBUS_PRESENT_FLAG  - VBUS present status changed

    /**
     * @brief Read raw FLAG0 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFlag0Raw(uint8_t &out);

    /**
     * @brief Read and decode FLAG0 into a structured representation.
     *
     * FLAG registers are edge/event indicators (typically latched)
     * related to status changes and rising-edge detections.
     *
     * @param f Output decoded flag structure
     * @return true on success, false on I2C error
     */
    bool getFlag0(Flag0 &f);

    /**
     * @brief Check if any FLAG0 event is active.
     *
     * @param f Decoded FLAG0 structure
     * @return true if at least one FLAG0 bit is set, otherwise false
     */
    bool anyFlag0Active(const Flag0 &f);

    // --- FLAG1 (REG 0x23) ---
    // [7] CHG_FLAG           - Charge status changed
    // [6] ICO_FLAG           - ICO status changed
    // [5] reserved
    // [4] VBUS_FLAG          - VBUS status changed
    // [3] reserved
    // [2] TREG_FLAG          - Thermal regulation threshold event
    // [1] VBAT_PRESENT_FLAG  - VBAT present status changed
    // [0] BC1_2_DONE_FLAG    - BC1.2 detection status changed

    /**
     * @brief Read raw FLAG1 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFlag1Raw(uint8_t &out);

    /**
     * @brief Read and decode FLAG1 into a structured representation.
     *
     * Includes charging state changes, ICO changes, VBUS status changes,
     * thermal regulation events, and BC1.2 completion changes.
     *
     * @param f Output decoded flag structure
     * @return true on success, false on I2C error
     */
    bool getFlag1(Flag1 &f);

    /**
     * @brief Check if any FLAG1 event is active.
     *
     * @param f Decoded FLAG1 structure
     * @return true if at least one FLAG1 bit is set, otherwise false
     */
    bool anyFlag1Active(const Flag1 &f);

    // --- FLAG2 (REG 0x24) ---
    // [7] reserved
    // [6] DPDM_DONE_FLAG     - D+/D- detection completed
    // [5] ADC_DONE_FLAG      - ADC conversion completed (one-shot mode only)
    // [4] VSYS_FLAG          - Entered/exited VSYSMIN regulation
    // [3] CHG_TMR_FLAG       - Fast charge timer expired event
    // [2] TRICHG_TMR_FLAG    - Trickle charge timer expired event
    // [1] PRECHG_TMR_FLAG    - Pre-charge timer expired event
    // [0] TOPOFF_TMR_FLAG    - Top-off timer expired event

    /**
     * @brief Read raw FLAG2 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFlag2Raw(uint8_t &out);

    /**
     * @brief Read and decode FLAG2 into a structured representation.
     *
     * Includes DPDM completion, ADC one-shot completion, VSYSMIN transitions,
     * and charge phase timer expiration events.
     *
     * @param f Output decoded flag structure
     * @return true on success, false on I2C error
     */
    bool getFlag2(Flag2 &f);

    /**
     * @brief Check if any FLAG2 event is active.
     *
     * @param f Decoded FLAG2 structure
     * @return true if at least one FLAG2 bit is set, otherwise false
     */
    bool anyFlag2Active(const Flag2 &f);

    // --- FLAG3 (REG 0x25) ---
    // [7:5] reserved
    // [4] VBATOTG_LOW_FLAG  - VBAT too low to enable OTG mode
    // [3] TS_COLD_FLAG      - TS crossed cold threshold (T1)
    // [2] TS_COOL_FLAG      - TS crossed cool threshold (T2)
    // [1] TS_WARM_FLAG      - TS crossed warm threshold (T3)
    // [0] TS_HOT_FLAG       - TS crossed hot threshold (T5)

    /**
     * @brief Read raw FLAG3 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFlag3Raw(uint8_t &out);

    /**
     * @brief Read and decode FLAG3 into a structured representation.
     *
     * Includes OTG low-battery events and TS threshold crossing events.
     *
     * @param f Output decoded flag structure
     * @return true on success, false on I2C error
     */
    bool getFlag3(Flag3 &f);

    /**
     * @brief Check if any FLAG3 event is active.
     *
     * @param f Decoded FLAG3 structure
     * @return true if at least one FLAG3 bit is set, otherwise false
     */
    bool anyFlag3Active(const Flag3 &f);

    // --- Fault flags ---

    // --- FAULT_FLAG0 (REG 0x26) ---
    // [7] IBAT_REG_FLAG   - Enter/exit IBAT regulation event
    // [6] VBUS_OVP_FLAG   - Enter VBUS OVP event
    // [5] VBAT_OVP_FLAG   - Enter VBAT OVP event
    // [4] IBUS_OCP_FLAG   - Enter IBUS OCP event
    // [3] IBAT_OCP_FLAG   - Enter discharged OCP event
    // [2] CONV_OCP_FLAG   - Enter converter OCP event
    // [1] VAC2_OVP_FLAG   - Enter VAC2 OVP event
    // [0] VAC1_OVP_FLAG   - Enter VAC1 OVP event

    /**
     * @brief Read raw FAULT_FLAG0 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFaultFlag0Raw(uint8_t &out);

    /**
     * @brief Read and decode FAULT_FLAG0 into a structured representation.
     *
     * Fault flag registers indicate fault events (typically latched)
     * such as entering a protection state.
     *
     * @param f Output decoded fault-flag structure
     * @return true on success, false on I2C error
     */
    bool getFaultFlag0(FaultFlag0 &f);

    /**
     * @brief Check if any FAULT_FLAG0 event is active.
     *
     * @param f Decoded FAULT_FLAG0 structure
     * @return true if at least one FAULT_FLAG0 bit is set, otherwise false
     */
    bool anyFaultFlag0Active(const FaultFlag0 &f);

    // --- FAULT_FLAG1 (REG 0x27) ---
    // [7] VSYS_SHORT_FLAG  - Stop switching due to VSYS short circuit
    // [6] VSYS_OVP_FLAG    - Stop switching due to VSYS over-voltage
    // [5] OTG_OVP_FLAG     - Stop OTG due to VBUS over-voltage
    // [4] OTG_UVP_FLAG     - Stop OTG due to VBUS under-voltage
    // [3] reserved
    // [2] TSHUT_FLAG       - Thermal shutdown threshold event
    // [1:0] reserved

    /**
     * @brief Read raw FAULT_FLAG1 register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFaultFlag1Raw(uint8_t &out);

    /**
     * @brief Read and decode FAULT_FLAG1 into a structured representation.
     *
     * Includes VSYS protection events, OTG stop events, and thermal shutdown events.
     *
     * @param f Output decoded fault-flag structure
     * @return true on success, false on I2C error
     */
    bool getFaultFlag1(FaultFlag1 &f);

    /**
     * @brief Check if any FAULT_FLAG1 event is active.
     *
     * @param f Decoded FAULT_FLAG1 structure
     * @return true if at least one FAULT_FLAG1 bit is set, otherwise false
     */
    bool anyFaultFlag1Active(const FaultFlag1 &f);

    // --- Masks ---

    // --- MASK0 (REG 0x28) ---
    // Mask bits: 0 = event produces INT pulse, 1 = event does NOT produce INT pulse (masked)
    //
    // [7] IINDPM_MASK        - Mask IINDPM/IOTG event
    // [6] VINDPM_MASK        - Mask VINDPM/VOTG event
    // [5] WD_MASK            - Mask watchdog expired event
    // [4] POORSRC_MASK       - Mask poor source event
    // [3] PG_MASK            - Mask PG toggle event
    // [2] AC2_PRESENT_MASK   - Mask VAC2 present change event
    // [1] AC1_PRESENT_MASK   - Mask VAC1 present change event
    // [0] VBUS_PRESENT_MASK  - Mask VBUS present change event

    /**
     * @brief Read raw MASK0 register value.
     *
     * Mask bits use inverted logic:
     * - 0 = unmasked (event can generate an INT pulse)
     * - 1 = masked   (event does NOT generate an INT pulse)
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getMask0Raw(uint8_t &out);

    /**
     * @brief Write raw MASK0 register value.
     *
     * Mask bits use inverted logic:
     * - 0 = unmasked (event can generate an INT pulse)
     * - 1 = masked   (event does NOT generate an INT pulse)
     *
     * @param value Raw register value to write
     * @return true on success, false on I2C error
     */
    bool setMask0Raw(uint8_t value);

    /**
     * @brief Read and decode MASK0 into a structured representation.
     *
     * Each field in the Mask0 structure uses normal boolean naming:
     * true  = masked, false = unmasked.
     *
     * @param m Output decoded mask structure
     * @return true on success, false on I2C error
     */
    bool getMask0(Mask0 &m);

    /**
     * @brief Encode and write MASK0 from a structured representation.
     *
     * Each field in the Mask0 structure uses:
     * true  = masked (bit = 1), false = unmasked (bit = 0).
     *
     * @param m Mask configuration to write
     * @return true on success, false on I2C error
     */
    bool setMask0(const Mask0 &m);

    // MASK0 setters (1 = masked, 0 = unmasked)

    /**
     * @brief Mask or unmask the IINDPM/IOTG event (IINDPM_MASK, bit 7).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setIindpmMask(bool masked);

    /**
     * @brief Mask or unmask the VINDPM/VOTG event (VINDPM_MASK, bit 6).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVindpmMask(bool masked);

    /**
     * @brief Mask or unmask the watchdog expired event (WD_MASK, bit 5).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setWatchdogMask(bool masked);

    /**
     * @brief Mask or unmask the poor source event (POORSRC_MASK, bit 4).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setPoorSourceMask(bool masked);

    /**
     * @brief Mask or unmask the power-good toggle event (PG_MASK, bit 3).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setPowerGoodMask(bool masked);

    /**
     * @brief Mask or unmask the VAC2 present change event (AC2_PRESENT_MASK, bit 2).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVac2PresentMask(bool masked);

    /**
     * @brief Mask or unmask the VAC1 present change event (AC1_PRESENT_MASK, bit 1).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVac1PresentMask(bool masked);

    /**
     * @brief Mask or unmask the VBUS present change event (VBUS_PRESENT_MASK, bit 0).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVbusPresentMask(bool masked);

    // --- MASK1 (REG 0x29) ---
    // Mask bits: 0 = event produces INT pulse, 1 = event does NOT produce INT pulse (masked)
    //
    // [7] CHG_MASK           - Charge status change mask
    // [6] ICO_MASK           - ICO status change mask
    // [5] reserved
    // [4] VBUS_MASK          - VBUS status change mask
    // [3] reserved
    // [2] TREG_MASK          - Thermal regulation entry mask
    // [1] VBAT_PRESENT_MASK  - VBAT present status change mask
    // [0] BC1_2_DONE_MASK    - BC1.2 detection status change mask

    /**
     * @brief Read raw MASK1 register value.
     *
     * Mask bits use inverted logic:
     * - 0 = unmasked (event can generate an INT pulse)
     * - 1 = masked   (event does NOT generate an INT pulse)
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getMask1Raw(uint8_t &out);

    /**
     * @brief Read and decode MASK1 into a structured representation.
     *
     * Each field in the Mask1 structure uses:
     * true  = masked, false = unmasked.
     *
     * @param m Output decoded mask structure
     * @return true on success, false on I2C error
     */
    bool getMask1(Mask1 &m);

    /**
     * @brief Encode and write MASK1 from a structured representation.
     *
     * Each field in the Mask1 structure uses:
     * true  = masked (bit = 1), false = unmasked (bit = 0).
     *
     * @param m Mask configuration to write
     * @return true on success, false on I2C error
     */
    bool setMask1(const Mask1 &m);

    // Per-bit setters (1 = masked, 0 = unmasked)

    /**
     * @brief Mask or unmask charge status change events (CHG_MASK, bit 7).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setChgMask(bool masked);

    /**
     * @brief Mask or unmask ICO status change events (ICO_MASK, bit 6).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setIcoMask(bool masked);

    /**
     * @brief Mask or unmask VBUS status change events (VBUS_MASK, bit 4).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVbusMask(bool masked);

    /**
     * @brief Mask or unmask thermal regulation entry events (TREG_MASK, bit 2).
     *
     * Note: This typically indicates entering/exiting thermal regulation
     * depending on device behavior and flag implementation.
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTregMask(bool masked);

    /**
     * @brief Mask or unmask battery present status change events (VBAT_PRESENT_MASK, bit 1).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVbatPresentMask(bool masked);

    /**
     * @brief Mask or unmask BC1.2 detection status change events (BC1_2_DONE_MASK, bit 0).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setBc12DoneMask(bool masked);

    // --- MASK2 (REG 0x2A) ---
    // Mask bits: 0 = event produces INT pulse, 1 = event does NOT produce INT pulse (masked)
    //
    // [7] reserved
    // [6] DPDM_DONE_MASK     - D+/D- detection done mask
    // [5] ADC_DONE_MASK      - ADC conversion done mask (one-shot mode)
    // [4] VSYS_MASK          - VSYSMIN regulation enter/exit mask
    // [3] CHG_TMR_MASK       - Fast charge timer expire mask
    // [2] TRICHG_TMR_MASK    - Trickle charge timer expire mask
    // [1] PRECHG_TMR_MASK    - Pre-charge timer expire mask
    // [0] TOPOFF_TMR_MASK    - Top-off timer expire mask

    /**
     * @brief Read raw MASK2 register value.
     *
     * Mask bits use inverted logic:
     * - 0 = unmasked (event can generate an INT pulse)
     * - 1 = masked   (event does NOT generate an INT pulse)
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getMask2Raw(uint8_t &out);

    /**
     * @brief Read and decode MASK2 into a structured representation.
     *
     * Each field in the Mask2 structure uses:
     * true  = masked, false = unmasked.
     *
     * @param m Output decoded mask structure
     * @return true on success, false on I2C error
     */
    bool getMask2(Mask2 &m);

    /**
     * @brief Encode and write MASK2 from a structured representation.
     *
     * Each field in the Mask2 structure uses:
     * true  = masked (bit = 1), false = unmasked (bit = 0).
     *
     * @param m Mask configuration to write
     * @return true on success, false on I2C error
     */
    bool setMask2(const Mask2 &m);

    /**
     * @brief Mask or unmask DPDM completion events (DPDM_DONE_MASK, bit 6).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setDpdmDoneMask(bool masked);

    /**
     * @brief Mask or unmask ADC one-shot completion events (ADC_DONE_MASK, bit 5).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setAdcDoneMask(bool masked);

    /**
     * @brief Mask or unmask VSYSMIN regulation enter/exit events (VSYS_MASK, bit 4).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVsysMinMask(bool masked);

    /**
     * @brief Mask or unmask fast charge timer expiration events (CHG_TMR_MASK, bit 3).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setFastChargeTimerMask(bool masked);

    /**
     * @brief Mask or unmask trickle charge timer expiration events (TRICHG_TMR_MASK, bit 2).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTrickleTimerMask(bool masked);

    /**
     * @brief Mask or unmask precharge timer expiration events (PRECHG_TMR_MASK, bit 1).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setPrechargeTimerMask(bool masked);

    /**
     * @brief Mask or unmask top-off timer expiration events (TOPOFF_TMR_MASK, bit 0).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTopoffTimerMask(bool masked);

    // --- MASK3 (REG 0x2B) ---
    // Mask bits: 0 = event produces INT pulse, 1 = event does NOT produce INT pulse (masked)
    //
    // [7:5] reserved
    // [4] VBATOTG_LOW_MASK  - VBAT too low for OTG event mask
    // [3] TS_COLD_MASK      - TS crossed cold threshold (T1) mask
    // [2] TS_COOL_MASK      - TS crossed cool threshold (T2) mask
    // [1] TS_WARM_MASK      - TS crossed warm threshold (T3) mask
    // [0] TS_HOT_MASK       - TS crossed hot threshold (T5) mask

    /**
     * @brief Read raw MASK3 register value.
     *
     * Mask bits use inverted logic:
     * - 0 = unmasked (event can generate an INT pulse)
     * - 1 = masked   (event does NOT generate an INT pulse)
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getMask3Raw(uint8_t &out);

    /**
     * @brief Read and decode MASK3 into a structured representation.
     *
     * Each field in the Mask3 structure uses:
     * true  = masked, false = unmasked.
     *
     * @param m Output decoded mask structure
     * @return true on success, false on I2C error
     */
    bool getMask3(Mask3 &m);

    /**
     * @brief Encode and write MASK3 from a structured representation.
     *
     * Each field in the Mask3 structure uses:
     * true  = masked (bit = 1), false = unmasked (bit = 0).
     *
     * @param m Mask configuration to write
     * @return true on success, false on I2C error
     */
    bool setMask3(const Mask3 &m);

    /**
     * @brief Mask or unmask VBAT too low for OTG events (VBATOTG_LOW_MASK, bit 4).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVbatOtgLowMask(bool masked);

    /**
     * @brief Mask or unmask TS cold threshold crossing events (TS_COLD_MASK, bit 3).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTsColdMask(bool masked);

    /**
     * @brief Mask or unmask TS cool threshold crossing events (TS_COOL_MASK, bit 2).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTsCoolMask(bool masked);

    /**
     * @brief Mask or unmask TS warm threshold crossing events (TS_WARM_MASK, bit 1).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTsWarmMask(bool masked);

    /**
     * @brief Mask or unmask TS hot threshold crossing events (TS_HOT_MASK, bit 0).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTsHotMask(bool masked);

    // --- FAULT_MASK0 (REG 0x2C) ---
    // Mask bits: 0 = fault event produces INT pulse, 1 = fault event does NOT produce INT pulse (masked)
    //
    // [7] IBAT_REG_MASK   - IBAT regulation enter/exit mask
    // [6] VBUS_OVP_MASK   - VBUS OVP entry mask
    // [5] VBAT_OVP_MASK   - VBAT OVP entry mask
    // [4] IBUS_OCP_MASK   - IBUS OCP fault mask
    // [3] IBAT_OCP_MASK   - IBAT OCP fault mask
    // [2] CONV_OCP_MASK   - Converter OCP fault mask
    // [1] VAC2_OVP_MASK   - VAC2 OVP entry mask
    // [0] VAC1_OVP_MASK   - VAC1 OVP entry mask

    /**
     * @brief Read raw FAULT_MASK0 register value.
     *
     * Fault mask bits use inverted logic:
     * - 0 = unmasked (fault event can generate an INT pulse)
     * - 1 = masked   (fault event does NOT generate an INT pulse)
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFaultMask0Raw(uint8_t &out);

    /**
     * @brief Read and decode FAULT_MASK0 into a structured representation.
     *
     * Each field in the FaultMask0 structure uses:
     * true  = masked, false = unmasked.
     *
     * @param m Output decoded fault-mask structure
     * @return true on success, false on I2C error
     */
    bool getFaultMask0(FaultMask0 &m);

    /**
     * @brief Encode and write FAULT_MASK0 from a structured representation.
     *
     * Each field in the FaultMask0 structure uses:
     * true  = masked (bit = 1), false = unmasked (bit = 0).
     *
     * @param m Fault mask configuration to write
     * @return true on success, false on I2C error
     */
    bool setFaultMask0(const FaultMask0 &m);

    /**
     * @brief Mask or unmask IBAT regulation enter/exit events (IBAT_REG_MASK, bit 7).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setIbatRegFaultMask(bool masked);

    /**
     * @brief Mask or unmask VBUS OVP entry events (VBUS_OVP_MASK, bit 6).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVbusOvpFaultMask(bool masked);

    /**
     * @brief Mask or unmask VBAT OVP entry events (VBAT_OVP_MASK, bit 5).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVbatOvpFaultMask(bool masked);

    /**
     * @brief Mask or unmask IBUS over-current protection events (IBUS_OCP_MASK, bit 4).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setIbusOcpFaultMask(bool masked);

    /**
     * @brief Mask or unmask IBAT over-current protection events (IBAT_OCP_MASK, bit 3).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setIbatOcpFaultMask(bool masked);

    /**
     * @brief Mask or unmask converter over-current protection events (CONV_OCP_MASK, bit 2).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setConvOcpFaultMask(bool masked);

    /**
     * @brief Mask or unmask VAC2 over-voltage protection entry events (VAC2_OVP_MASK, bit 1).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVac2OvpFaultMask(bool masked);

    /**
     * @brief Mask or unmask VAC1 over-voltage protection entry events (VAC1_OVP_MASK, bit 0).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVac1OvpFaultMask(bool masked);

    // --- FAULT_MASK1 (REG 0x2D) ---
    // Mask bits: 0 = fault event produces INT pulse, 1 = fault event does NOT produce INT pulse (masked)
    //
    // [7] VSYS_SHORT_MASK  - VSYS short circuit fault mask
    // [6] VSYS_OVP_MASK    - VSYS over-voltage fault mask
    // [5] OTG_OVP_MASK     - OTG VBUS over-voltage fault mask
    // [4] OTG_UVP_MASK     - OTG VBUS under-voltage fault mask
    // [3] reserved
    // [2] TSHUT_MASK       - Thermal shutdown fault mask
    // [1:0] reserved

    /**
     * @brief Read raw FAULT_MASK1 register value.
     *
     * Fault mask bits use inverted logic:
     * - 0 = unmasked (fault event can generate an INT pulse)
     * - 1 = masked   (fault event does NOT generate an INT pulse)
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getFaultMask1Raw(uint8_t &out);

    /**
     * @brief Read and decode FAULT_MASK1 into a structured representation.
     *
     * Each field in the FaultMask1 structure uses:
     * true  = masked, false = unmasked.
     *
     * @param m Output decoded fault-mask structure
     * @return true on success, false on I2C error
     */
    bool getFaultMask1(FaultMask1 &m);

    /**
     * @brief Encode and write FAULT_MASK1 from a structured representation.
     *
     * Each field in the FaultMask1 structure uses:
     * true  = masked (bit = 1), false = unmasked (bit = 0).
     *
     * @param m Fault mask configuration to write
     * @return true on success, false on I2C error
     */
    bool setFaultMask1(const FaultMask1 &m);

    /**
     * @brief Mask or unmask VSYS short-circuit fault events (VSYS_SHORT_MASK, bit 7).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVsysShortFaultMask(bool masked);

    /**
     * @brief Mask or unmask VSYS over-voltage fault events (VSYS_OVP_MASK, bit 6).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setVsysOvpFaultMask(bool masked);

    /**
     * @brief Mask or unmask OTG VBUS over-voltage fault events (OTG_OVP_MASK, bit 5).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setOtgOvpFaultMask(bool masked);

    /**
     * @brief Mask or unmask OTG VBUS under-voltage fault events (OTG_UVP_MASK, bit 4).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setOtgUvpFaultMask(bool masked);

    /**
     * @brief Mask or unmask thermal shutdown fault events (TSHUT_MASK, bit 2).
     *
     * @param masked true to mask (disable INT pulse), false to unmask
     * @return true on success, false on I2C error
     */
    bool setTshutFaultMask(bool masked);

    // --- ADC configuration ---

    // --- ADC_CTRL (REG 0x2E) ---
    // [7]   ADC_EN          - ADC enable
    // [6]   ADC_RATE        - 0=continuous, 1=one-shot
    // [5:4] ADC_SAMPLE_1:0  - sample speed / effective resolution
    // [3]   ADC_AVG         - 0=single, 1=running average
    // [2]   ADC_AVG_INIT    - 0=use existing value, 1=start with new conversion
    // [1:0] reserved

    /**
     * @brief Read raw ADC_CTRL register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getAdcCtrlRaw(uint8_t &out);

    /**
     * @brief Read and decode ADC_CTRL into a structured representation.
     *
     * Populates the provided AdcCtrl structure with decoded ADC configuration.
     *
     * @param a Output decoded ADC control structure
     * @return true on success, false on I2C error
     */
    bool getAdcCtrl(AdcCtrl &a);

    /**
     * @brief Encode and write ADC_CTRL from a structured representation.
     *
     * Writes all ADC control fields in one operation.
     *
     * @param a ADC control configuration to write
     * @return true on success, false on I2C error
     */
    bool setAdcCtrl(const AdcCtrl &a);

    /**
     * @brief Enable or disable the ADC (ADC_EN, bit 7).
     *
     * @param enable true to enable the ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setAdcEnabled(bool enable);

    /**
     * @brief Set ADC conversion mode (ADC_RATE, bit 6).
     *
     * Selects continuous conversions or one-shot conversions.
     *
     * @param rate Desired ADC rate (continuous or one-shot)
     * @return true on success, false on I2C error
     */
    bool setAdcRate(AdcRate rate);

    /**
     * @brief Set ADC sample speed / effective resolution (ADC_SAMPLE[5:4]).
     *
     * Lower resolution settings are faster but less accurate.
     *
     * @param sample Desired ADC sample setting
     * @return true on success, false on I2C error
     */
    bool setAdcSample(AdcSample sample);

    /**
     * @brief Enable or disable running average filtering (ADC_AVG, bit 3).
     *
     * When enabled, ADC outputs are filtered using a running average.
     *
     * @param enable true to enable running average, false for single conversion output
     * @return true on success, false on I2C error
     */
    bool setAdcRunningAverage(bool enable);

    /**
     * @brief Configure running average initialization behavior (ADC_AVG_INIT, bit 2).
     *
     * - false: use existing average accumulator value
     * - true:  start the average using a new conversion
     *
     * @param enable true to start with a new conversion
     * @return true on success, false on I2C error
     */
    bool setAdcAvgInitNewConversion(bool enable);

    // --- ADC_DIS0 (REG 0x2F) ---
    // Note: 0 = enabled, 1 = disabled
    //
    // [7] IBUS_ADC_DIS  - IBUS ADC disable
    // [6] IBAT_ADC_DIS  - IBAT ADC disable
    // [5] VBUS_ADC_DIS  - VBUS ADC disable
    // [4] VBAT_ADC_DIS  - VBAT ADC disable
    // [3] VSYS_ADC_DIS  - VSYS ADC disable
    // [2] TS_ADC_DIS    - TS ADC disable
    // [1] TDIE_ADC_DIS  - TDIE ADC disable
    // [0] reserved

    /**
     * @brief Read raw ADC_DIS0 register value.
     *
     * Bits use inverted logic:
     * - 0 = channel enabled
     * - 1 = channel disabled
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getAdcDis0Raw(uint8_t &out);

    /**
     * @brief Read and decode ADC_DIS0 into a structured representation.
     *
     * Each field in the AdcDis0 structure uses normal boolean naming:
     * true  = channel disabled, false = channel enabled.
     *
     * @param a Output decoded ADC channel-disable structure
     * @return true on success, false on I2C error
     */
    bool getAdcDis0(AdcDis0 &a);

    /**
     * @brief Encode and write ADC_DIS0 from a structured representation.
     *
     * Each field in the AdcDis0 structure uses:
     * true  = disable channel (bit = 1)
     * false = enable channel  (bit = 0)
     *
     * @param a ADC channel-disable configuration to write
     * @return true on success, false on I2C error
     */
    bool setAdcDis0(const AdcDis0 &a);

    /**
     * @brief Enable or disable the IBUS ADC channel.
     *
     * @param enable true to enable IBUS ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setIbusAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the IBAT ADC channel.
     *
     * @param enable true to enable IBAT ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setIbatAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the VBUS ADC channel.
     *
     * @note Register bit is VBUS_ADC_DIS (1 = disabled, 0 = enabled).
     *
     * @param enable true to enable VBUS ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setVbusAdcEnabled(bool enable = true); // 0=disabled, 1=enabled

    /**
     * @brief Enable or disable the VBAT ADC channel.
     *
     * @param enable true to enable VBAT ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setVbatAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the VSYS ADC channel.
     *
     * @param enable true to enable VSYS ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setVsysAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the TS (thermistor) ADC channel.
     *
     * @param enable true to enable TS ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setTsAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the TDIE (die temperature) ADC channel.
     *
     * @param enable true to enable TDIE ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setTdieAdcEnabled(bool enable = true);

    // --- ADC_DIS1 (REG 0x30) ---
    // Note: 0 = enabled, 1 = disabled
    //
    // [7] DP_ADC_DIS    - D+ ADC disable
    // [6] DM_ADC_DIS    - D- ADC disable
    // [5] VAC2_ADC_DIS  - VAC2 ADC disable
    // [4] VAC1_ADC_DIS  - VAC1 ADC disable
    // [3:0] reserved

    /**
     * @brief Read raw ADC_DIS1 register value.
     *
     * Bits use inverted logic:
     * - 0 = channel enabled
     * - 1 = channel disabled
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getAdcDis1Raw(uint8_t &out);

    /**
     * @brief Read and decode ADC_DIS1 into a structured representation.
     *
     * Each field in the AdcDis1 structure uses normal boolean naming:
     * true  = channel disabled, false = channel enabled.
     *
     * @param a Output decoded ADC channel-disable structure
     * @return true on success, false on I2C error
     */
    bool getAdcDis1(AdcDis1 &a);

    /**
     * @brief Encode and write ADC_DIS1 from a structured representation.
     *
     * Each field in the AdcDis1 structure uses:
     * true  = disable channel (bit = 1)
     * false = enable channel  (bit = 0)
     *
     * @param a ADC channel-disable configuration to write
     * @return true on success, false on I2C error
     */
    bool setAdcDis1(const AdcDis1 &a);

    /**
     * @brief Enable or disable the D+ ADC channel.
     *
     * @param enable true to enable D+ ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setDpAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the D- ADC channel.
     *
     * @param enable true to enable D- ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setDmAdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the VAC2 ADC channel.
     *
     * @param enable true to enable VAC2 ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setVac2AdcEnabled(bool enable = true);

    /**
     * @brief Enable or disable the VAC1 ADC channel.
     *
     * @param enable true to enable VAC1 ADC, false to disable
     * @return true on success, false on I2C error
     */
    bool setVac1AdcEnabled(bool enable = true);

    // --- DPDM ---

    // --- DPDM_DRIVER (REG 0x47) ---
    // [7:5] DPLUS_DAC_2:0   - D+ output driver level
    // [4:2] DMINUS_DAC_2:0  - D- output driver level
    // [1:0] reserved

    /**
     * @brief Read raw DPDM_DRIVER register value.
     *
     * @param out Raw register value
     * @return true on success, false on I2C error
     */
    bool getDpdmDriverRaw(uint8_t &out);

    /**
     * @brief Read and decode DPDM_DRIVER into a structured representation.
     *
     * Provides access to the configured D+ and D- DAC driver levels.
     *
     * @param d Output decoded DPDM driver structure
     * @return true on success, false on I2C error
     */
    bool getDpdmDriver(DpdmDriver &d);

    /**
     * @brief Encode and write DPDM_DRIVER from a structured representation.
     *
     * @param d DPDM driver configuration to write
     * @return true on success, false on I2C error
     */
    bool setDpdmDriver(const DpdmDriver &d);

    /**
     * @brief Set D+ output driver DAC level (DPLUS_DAC[7:5]).
     *
     * Used for manual DPDM / adapter detection signaling.
     *
     * @param dp Desired D+ DAC setting
     * @return true on success, false on I2C error
     */
    bool setDplusDac(DpDac dp);

    /**
     * @brief Set D- output driver DAC level (DMINUS_DAC[4:2]).
     *
     * Used for manual DPDM / adapter detection signaling.
     *
     * @param dm Desired D- DAC setting
     * @return true on success, false on I2C error
     */
    bool setDminusDac(DmDac dm);

    // --- Part information ---

    /**
     * @brief Read the device part information register(s).
     *
     * Returns the raw part info value as provided by the IC (typically includes
     * part number and/or revision fields depending on the datasheet definition).
     *
     * @param out Raw part information value
     * @return true on success, false on I2C error
     */
    bool getPartInfo(uint8_t &out);

    // --- Measurements ---

    /**
     * @brief Read IBUS current in milliamperes.
     *
     * Uses the IBUS ADC channel. Typical scaling is 1 LSB = 1 mA.
     * The ADC must be enabled and the IBUS channel must not be disabled.
     *
     * @param ma Output current in mA
     * @return true on success, false on I2C error
     */
    bool readIbus_mA(int16_t &ma); // IBUS ADC (1 LSB = 1 mA)

    /**
     * @brief Read IBAT current in milliamperes.
     *
     * Uses the IBAT ADC channel. Typical scaling is 1 LSB = 1 mA.
     * The ADC must be enabled and the IBAT channel must not be disabled.
     *
     * @param ma Output current in mA
     * @return true on success, false on I2C error
     */
    bool readIbat_mA(int16_t &ma); // IBAT ADC (1 LSB = 1 mA)

    /**
     * @brief Read VBUS voltage in millivolts.
     *
     * Uses the VBUS ADC channel. Typical scaling is 1 LSB = 1 mV.
     * The ADC must be enabled and the VBUS channel must not be disabled.
     *
     * @param mv Output voltage in mV
     * @return true on success, false on I2C error
     */
    bool readVbus_mV(uint16_t &mv); // VBUS ADC (1 LSB = 1 mV)

    /**
     * @brief Read VAC1 voltage in millivolts.
     *
     * Uses the VAC1 ADC channel. Typical scaling is 1 LSB = 1 mV.
     * The ADC must be enabled and the VAC1 channel must not be disabled.
     *
     * @param mv Output voltage in mV
     * @return true on success, false on I2C error
     */
    bool readVac1_mV(uint16_t &mv); // VAC1 ADC (1 LSB = 1 mV)

    /**
     * @brief Read VAC2 voltage in millivolts.
     *
     * Uses the VAC2 ADC channel. Typical scaling is 1 LSB = 1 mV.
     * The ADC must be enabled and the VAC2 channel must not be disabled.
     *
     * @param mv Output voltage in mV
     * @return true on success, false on I2C error
     */
    bool readVac2_mV(uint16_t &mv); // VAC2 ADC (1 LSB = 1 mV)

    /**
     * @brief Read VBAT voltage in millivolts.
     *
     * Uses the VBAT ADC channel. Typical scaling is 1 LSB = 1 mV.
     * The ADC must be enabled and the VBAT channel must not be disabled.
     *
     * @param mv Output voltage in mV
     * @return true on success, false on I2C error
     */
    bool readVbat_mV(uint16_t &mv); // VBAT ADC (1 LSB = 1 mV)

    /**
     * @brief Read VSYS voltage in millivolts.
     *
     * Uses the VSYS ADC channel. Typical scaling is 1 LSB = 1 mV.
     * The ADC must be enabled and the VSYS channel must not be disabled.
     *
     * @param mv Output voltage in mV
     * @return true on success, false on I2C error
     */
    bool readVsys_mV(uint16_t &mv); // VSYS ADC (1 LSB = 1 mV)

    /**
     * @brief Read raw TS (thermistor) ADC value.
     *
     * Returns the raw ADC code. Converting this value to temperature
     * depends on the NTC network and scaling described in the datasheet.
     *
     * @return Raw TS ADC code
     */
    uint16_t readTsRaw();           // TS ADC (raw value, scaling TBD)

    /**
     * @brief Read raw TDIE (die temperature) ADC value.
     *
     * Returns the raw ADC code. Converting this value to degrees Celsius
     * depends on the datasheet scaling.
     *
     * @return Raw TDIE ADC code
     */
    uint16_t readTdieRaw();         // TDIE ADC (raw value, scaling TBD)

    /**
     * @brief Read raw D+ ADC value.
     *
     * Useful for diagnostics / DPDM-related measurements.
     *
     * @return Raw D+ ADC code
     */
    uint16_t readDpRaw();           // D+ ADC (raw value)

    /**
     * @brief Read raw D- ADC value.
     *
     * Useful for diagnostics / DPDM-related measurements.
     *
     * @return Raw D- ADC code
     */
    uint16_t readDmRaw();           // D- ADC (raw value)

    // --- Float API ---

#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API

    /**
     * @brief Get minimum system voltage in volts.
     *
     * Floating-point convenience wrapper around getMinSystemVoltage_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool getMinSystemVoltage_V(float &v);

    /**
     * @brief Set minimum system voltage in volts.
     *
     * Floating-point convenience wrapper around setMinSystemVoltage_mV().
     *
     * @param v Voltage in V
     * @return true on success, false on I2C error
     */
    bool setMinSystemVoltage_V(float v);

    /**
     * @brief Get charge voltage limit (VREG) in volts.
     *
     * Floating-point convenience wrapper around getChargeVoltageLimit_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool getChargeVoltageLimit_V(float &v);

    /**
     * @brief Set charge voltage limit (VREG) in volts.
     *
     * Floating-point convenience wrapper around setChargeVoltageLimit_mV().
     *
     * @param v Voltage in V
     * @return true on success, false on I2C error
     */
    bool setChargeVoltageLimit_V(float v);

    /**
     * @brief Get charge current limit (ICHG) in amperes.
     *
     * Floating-point convenience wrapper around getChargeCurrentLimit_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool getChargeCurrentLimit_A(float &a);

    /**
     * @brief Set charge current limit (ICHG) in amperes.
     *
     * Floating-point convenience wrapper around setChargeCurrentLimit_mA().
     *
     * @param a Current in A
     * @return true on success, false on I2C error
     */
    bool setChargeCurrentLimit_A(float a);

    /**
     * @brief Get input voltage limit (VINDPM) in volts.
     *
     * Floating-point convenience wrapper around getInputVoltageLimit_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool getInputVoltageLimit_V(float &v);

    /**
     * @brief Set input voltage limit (VINDPM) in volts.
     *
     * Floating-point convenience wrapper around setInputVoltageLimit_mV().
     *
     * @param v Voltage in V
     * @return true on success, false on I2C error
     */
    bool setInputVoltageLimit_V(float v);

    /**
     * @brief Get input current limit (IINDPM) in amperes.
     *
     * Floating-point convenience wrapper around getInputCurrentLimit_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool getInputCurrentLimit_A(float &a);

    /**
     * @brief Set input current limit (IINDPM) in amperes.
     *
     * Floating-point convenience wrapper around setInputCurrentLimit_mA().
     *
     * @param a Current in A
     * @return true on success, false on I2C error
     */
    bool setInputCurrentLimit_A(float a);

    /**
     * @brief Get precharge current limit in amperes.
     *
     * Floating-point convenience wrapper around getPrechargeCurrentLimit_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool getPrechargeCurrentLimit_A(float &a);

    /**
     * @brief Get termination current in amperes.
     *
     * Floating-point convenience wrapper around getTerminationCurrent_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool getTerminationCurrent_A(float &a);

    /**
     * @brief Get OTG output voltage in volts.
     *
     * Floating-point convenience wrapper around getOtgVoltage_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool getOtgVoltage_V(float &v);

    /**
     * @brief Set OTG output voltage in volts.
     *
     * Floating-point convenience wrapper around setOtgVoltage_mV().
     *
     * @param v Voltage in V
     * @return true on success, false on I2C error
     */
    bool setOtgVoltage_V(float v);

    /**
     * @brief Get OTG current limit in amperes.
     *
     * Floating-point convenience wrapper around getOtgCurrentLimit_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool getOtgCurrentLimit_A(float &a);

    /**
     * @brief Get VOC percentage as a floating-point factor.
     *
     * Converts VOC_PCT setting into a factor in the range ~0.56..1.00,
     * representing VINDPM = factor * VOC.
     *
     * @param factor Output factor (unitless)
     * @return true on success, false on I2C error
     */
    bool getVocPctFactor(float &factor);

    /**
     * @brief Get ICO/ILIM-derived input current limit in amperes.
     *
     * Floating-point convenience wrapper around getIcoInputCurrentLimit_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool getIcoInputCurrentLimit_A(float &a);

    /**
     * @brief Read IBUS current in amperes.
     *
     * Floating-point convenience wrapper around readIbus_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool readIbus_A(float &a);

    /**
     * @brief Read IBAT current in amperes.
     *
     * Floating-point convenience wrapper around readIbat_mA().
     *
     * @param a Output current in A
     * @return true on success, false on I2C error
     */
    bool readIbat_A(float &a);

    /**
     * @brief Read VBUS voltage in volts.
     *
     * Floating-point convenience wrapper around readVbus_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool readVbus_V(float &v);

    /**
     * @brief Read VAC1 voltage in volts.
     *
     * Floating-point convenience wrapper around readVac1_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool readVac1_V(float &v);

    /**
     * @brief Read VAC2 voltage in volts.
     *
     * Floating-point convenience wrapper around readVac2_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool readVac2_V(float &v);

    /**
     * @brief Read VBAT voltage in volts.
     *
     * Floating-point convenience wrapper around readVbat_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool readVbat_V(float &v);

    /**
     * @brief Read VSYS voltage in volts.
     *
     * Floating-point convenience wrapper around readVsys_mV().
     *
     * @param v Output voltage in V
     * @return true on success, false on I2C error
     */
    bool readVsys_V(float &v);

#endif

    // --- String API ---

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS

    /**
     * @brief Convert an Error code to a human-readable string.
     *
     * Useful for logging and debugging.
     *
     * @param e Error code
     * @return Pointer to a constant null-terminated string
     */
    static const char *errorToString(Error e);

    /**
     * @brief Convert precharge VBAT threshold setting to a human-readable string.
     *
     * @param t Precharge VBAT threshold enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *prechargeThresholdToString(BQ25672::PrechargeVbatThreshold t);

    /**
     * @brief Convert battery cell count setting to a human-readable string.
     *
     * @param c Cell count enum (1S..4S)
     * @return Pointer to a constant null-terminated string
     */
    static const char *cellToString(BQ25672::CellCount c);

    /**
     * @brief Convert recharge deglitch time setting to a human-readable string.
     *
     * @param t Recharge deglitch enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *rechgDeglitchToString(BQ25672::RechargeDeglitch t);

    /**
     * @brief Convert top-off timer setting to a human-readable string.
     *
     * @param t Top-off timer enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *topOffToString(BQ25672::TopOffTimer t);

    /**
     * @brief Convert fast charge timer setting to a human-readable string.
     *
     * @param t Fast charge timer enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *fastChgToString(BQ25672::FastChargeTimer t);

    /**
     * @brief Convert VAC over-voltage protection threshold to a human-readable string.
     *
     * @param t VAC OVP threshold enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *vacOvpToString(BQ25672::VacOvpThreshold t);

    /**
     * @brief Convert watchdog timer setting to a human-readable string.
     *
     * @param t Watchdog timer enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *watchdogToString(BQ25672::WatchdogTimer t);

    /**
     * @brief Convert IBAT regulation setting (OTG mode) to a human-readable string.
     *
     * @param r IBAT regulation enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *ibatRegToString(BQ25672::IbatRegOtg r);

    /**
     * @brief Convert charge status to a human-readable string.
     *
     * @param s Charge status enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *chargeStatusToString(BQ25672::ChargeStatus s);

    /**
     * @brief Convert VBUS status to a human-readable string.
     *
     * @param s VBUS status enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *vbusStatusToString(BQ25672::VbusStatus s);

    /**
     * @brief Convert ICO status to a human-readable string.
     *
     * @param s ICO status enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *icoStatusToString(BQ25672::IcoStatus s);

    /**
     * @brief Convert TS temperature range to a human-readable string.
     *
     * @param r TS range enum
     * @return Pointer to a constant null-terminated string
     */
    static const char *tsRangeToString(BQ25672::TsRange r);

#endif

private:
    /** @brief I2C bus instance used to communicate with the BQ25672. */
    TwoWire *m_wire;

    /** @brief 7-bit I2C slave address of the BQ25672 (default typically 0x6B). */
    uint8_t m_addr;

    /**
     * @brief BQ25672 register map.
     *
     * Strongly-typed register identifiers used by low-level read/write helpers.
     * Values correspond to the device's I2C register addresses.
     */
    enum class REG : uint8_t
    {
        // --- Configuration / limits ---
        MIN_SYS_V = 0x00,   // 0x00 Minimal system voltage (VSYSMIN)
        CHG_VLIM = 0x01,    // 0x01 Charge voltage limit (VREG)
                            // 0x02 reserved
        CHG_ILIM = 0x03,    // 0x03 Charge current limit (ICHG)
                            // 0x04 reserved
        IN_VLIM = 0x05,     // 0x05 Input voltage limit (VINDPM)
        IN_ILIM = 0x06,     // 0x06 Input current limit (IINDPM)
                            // 0x07 reserved
        PRECHG_CTRL = 0x08, // 0x08 Precharge control (VBAT threshold + IPRECHG)
        TERM_CTRL = 0x09,   // 0x09 Termination control (ITERM + REG_RST + STOP_WD_CHG)
        RECHG_CTRL = 0x0A,  // 0x0A Recharge control (cell count + deglitch + VRECHG)
        VOTG = 0x0B,        // 0x0B OTG voltage regulation (VOTG)
                            // 0x0C reserved
        IOTG = 0x0D,        // 0x0D OTG current limit / precharge safety timer
        TIMER_CTRL = 0x0E,  // 0x0E Safety timers and top-off timer control

        // --- Charger control ---
        CHG_CTRL0 = 0x0F, // 0x0F Charger control 0 (enable, ICO, HIZ, termination, etc.)
        CHG_CTRL1 = 0x10, // 0x10 Charger control 1 (VAC OVP, watchdog)
        CHG_CTRL2 = 0x11, // 0x11 Charger control 2 (DPDM/HVDCP/SFET control)
        CHG_CTRL3 = 0x12, // 0x12 Charger control 3 (OTG, PFM, OOA, wake delay, etc.)
        CHG_CTRL4 = 0x13, // 0x13 Charger control 4 (ACDRV, PWM freq, protections, VINDPM detect)
        CHG_CTRL5 = 0x14, // 0x14 Charger control 5 (SFET present, IBAT reg/OC, IINDPM/ILIM)

        // --- MPPT / temperature / NTC ---
        MPPT_CTRL = 0x15, // 0x15 MPPT VOC measurement control
        TEMP_CTRL = 0x16, // 0x16 Thermal thresholds and input pull-down enables
        NTC_CTRL0 = 0x17, // 0x17 JEITA charge voltage/current settings
        NTC_CTRL1 = 0x18, // 0x18 JEITA thresholds + OTG hot/cold thresholds + TS ignore
        ICO_ILIM = 0x19,  // 0x19 ICO-derived / ILIM-derived input current limit (read-only)
                          // 0x1A reserved

        // --- Status ---
        STAT0 = 0x1B, // 0x1B Status 0 (DPM, watchdog, power-good, input presence)
        STAT1 = 0x1C, // 0x1C Status 1 (charge status, VBUS status, BC1.2 done)
        STAT2 = 0x1D, // 0x1D Status 2 (ICO state, thermal regulation, DPDM, battery present)
        STAT3 = 0x1E, // 0x1E Status 3 (ACRB placed, ADC done, VSYSMIN regulation, timers)
        STAT4 = 0x1F, // 0x1F Status 4 (OTG low battery, TS range indicators)

        // --- Fault status ---
        FAULT0 = 0x20, // 0x20 Fault status 0 (OCP/OVP/regulation faults)
        FAULT1 = 0x21, // 0x21 Fault status 1 (VSYS faults, OTG faults, thermal shutdown)

        // --- Event / edge flags (latched) ---
        FLAG0 = 0x22, // 0x22 Flag 0 (input presence/PG/WD/DPM/poor source events)
        FLAG1 = 0x23, // 0x23 Flag 1 (charge/ICO/VBUS/TREG/VBAT/BC1.2 events)
        FLAG2 = 0x24, // 0x24 Flag 2 (DPDM/ADC done, VSYSMIN transitions, timer events)
        FLAG3 = 0x25, // 0x25 Flag 3 (TS threshold crossing + OTG low battery event)

        // --- Fault flags (latched) ---
        FAULT_FLAG0 = 0x26, // 0x26 Fault flag 0 (fault entry / regulation events)
        FAULT_FLAG1 = 0x27, // 0x27 Fault flag 1 (switching stop events + thermal shutdown event)

        // --- Interrupt masks ---
        MASK0 = 0x28, // 0x28 Mask 0 (maps FLAG0 events to INT)
        MASK1 = 0x29, // 0x29 Mask 1 (maps FLAG1 events to INT)
        MASK2 = 0x2A, // 0x2A Mask 2 (maps FLAG2 events to INT)
        MASK3 = 0x2B, // 0x2B Mask 3 (maps FLAG3 events to INT)

        // --- Fault interrupt masks ---
        FAULT_MASK0 = 0x2C, // 0x2C Fault mask 0 (maps FAULT_FLAG0 events to INT)
        FAULT_MASK1 = 0x2D, // 0x2D Fault mask 1 (maps FAULT_FLAG1 events to INT)

        // --- ADC control / channel enables ---
        ADC_CTRL = 0x2E, // 0x2E ADC configuration (enable, rate, sample, averaging)
        ADC_DIS0 = 0x2F, // 0x2F ADC function disable 0 (disable individual channels)
        ADC_DIS1 = 0x30, // 0x30 ADC function disable 1 (disable D+/D-/VAC channels)

        // --- ADC result registers (MSB-first pairs) ---
        IBUS_ADC = 0x31, // 0x31 IBUS ADC result (MSB)
                         // 0x32 reserved
        IBAT_ADC = 0x33, // 0x33 IBAT ADC result (MSB)
                         // 0x34 reserved
        VBUS_ADC = 0x35, // 0x35 VBUS ADC result (MSB)
                         // 0x36 reserved
        VAC1_ADC = 0x37, // 0x37 VAC1 ADC result (MSB)
                         // 0x38 reserved
        VAC2_ADC = 0x39, // 0x39 VAC2 ADC result (MSB)
                         // 0x3A reserved
        VBAT_ADC = 0x3B, // 0x3B VBAT ADC result (MSB)
                         // 0x3C reserved
        VSYS_ADC = 0x3D, // 0x3D VSYS ADC result (MSB)
                         // 0x3E reserved
        TS_ADC = 0x3F,   // 0x3F TS ADC result (MSB)
                         // 0x40 reserved
        TDIE_ADC = 0x41, // 0x41 TDIE ADC result (MSB)
                         // 0x42 reserved
        DP_ADC = 0x43,   // 0x43 D+ ADC result (MSB)
                         // 0x44 reserved
        DM_ADC = 0x45,   // 0x45 D- ADC result (MSB)
                         // 0x46 reserved

        // --- Misc ---
        DPDM_DRIVER = 0x47, // 0x47 Manual DPDM driver control (D+/D- DAC settings)
        PART_INFO = 0x48    // 0x48 Device identification / part information
    };

private:
    /**
     * @brief Read multiple consecutive bytes starting from a register.
     *
     * Performs an I2C burst read beginning at the specified register address.
     *
     * @param reg  Starting register address
     * @param buf  Pointer to destination buffer
     * @param len  Number of bytes to read
     * @return true on success, false on I2C error
     */
    bool readBytes(REG reg, uint8_t *buf, uint8_t len);

    /**
     * @brief Read an 8-bit register value.
     *
     * @param reg Register address
     * @param out Output value
     * @return true on success, false on I2C error
     */
    bool read8(REG reg, uint8_t &out);

    /**
     * @brief Write an 8-bit value to a register.
     *
     * @param reg Register address
     * @param val Value to write
     * @return true on success, false on I2C error
     */
    bool write8(REG reg, uint8_t val);

    /**
     * @brief Update specific bits in a register using a mask.
     *
     * Performs a read-modify-write operation:
     *   new_value = (old_value & ~mask) | (value & mask)
     *
     * @param reg   Register address
     * @param mask  Bit mask specifying which bits to update
     * @param value New bit values (already aligned to mask)
     * @return true on success, false on I2C error
     */
    bool updateBits(REG reg, uint8_t mask, uint8_t value);

    /**
     * @brief Read a 16-bit register value (MSB first).
     *
     * Reads two consecutive registers starting from the MSB register.
     *
     * @param reg_msb Register address of the MSB
     * @param out     Output 16-bit value
     * @return true on success, false on I2C error
     */
    bool read16(REG reg_msb, uint16_t &out);
    bool read16(REG reg_msb, int16_t &out);

    /**
     * @brief Write a 16-bit register value (MSB first).
     *
     * Writes two consecutive registers starting from the MSB register.
     *
     * @param reg_msb Register address of the MSB
     * @param val     16-bit value to write
     * @return true on success, false on I2C error
     */
    bool write16(REG reg_msb, uint16_t val);

    /**
     * @brief Verify that the connected device is a BQ25672.
     *
     * Typically checks part number and device revision fields
     * against expected values.
     *
     * @return true if the device matches BQ25672, otherwise false
     */
    bool isBQ25672();
};

#endif

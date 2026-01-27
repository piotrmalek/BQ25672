/******************************************************************************
full_read_dump.ino
BQ25672 Arduino Library – Full Read / Dump Example

Author: Piotr Malek
Repository: https://github.com/piotrmalek/BQ25672

This example performs a comprehensive readout of the TI BQ25672 battery charger
and power-path management IC.

It demonstrates how to:
- Initialize the BQ25672 device over I2C (Wire)
- Validate initialization and print human-readable error messages
- Read a broad set of configuration registers (limits, timers, MPPT, JEITA/NTC)
- Decode selected bitfields into meaningful status information
- Read ADC measurements (VBUS/VBAT/VSYS/VACx, IBUS/IBAT, TS/TDIE if enabled)
- Print both raw register values (HEX/BIN) and converted engineering units

Intended use:
- Quick bring-up / board validation
- Verifying register mapping in the library implementation
- Debugging unexpected charging behavior (input limits, DPM, thermal/JEITA events)

Compile-time configuration:
Library features can be enabled or disabled using preprocessor macros.
These macros may be defined:
- directly in this sketch before including BQ25672.h, or
- in an optional "BQ25672_config.h" file (recommended for larger projects).

Available options:
- BQ25672_ENABLE_FLOAT_API   (0/1) – enable floating-point helpers (V/A conversions)
- BQ25672_ENABLE_STRINGS     (0/1) – enable enum-to-string helpers for decoded fields

Notes:
- Some registers may be read-only or may change dynamically depending on the
  power source, battery state, and operating mode (forward/OTG).
- Certain fields can be locked depending on HW configuration (e.g. ship FET
  presence, ACDRV gates, adapter plug/unplug behavior).
- The log output is verbose by design. Use a faster serial baud rate if needed.

The example uses the default I2C interface (Wire).

License:
This example is distributed under the MIT License.
See the LICENSE file for details.

Distributed as-is; no warranty is given.
******************************************************************************/


#include <Wire.h>
#include <BQ25672.h>

BQ25672 chg(Wire);

// print 8bit HEX REG helper
static void printReg(const char *name, uint8_t v) {
    Serial.print(name);
    Serial.print(": 0x");
    if (v < 0x10) Serial.print("0");
    Serial.print(v, HEX);
    Serial.print(" (");
    Serial.print(v, BIN);
    Serial.println(")");
}

// print 16bit HEX REG helper
static void printReg(const char *name, uint16_t v) {
    Serial.print(name);
    Serial.print(": 0x");

    if (v < 0x1000) Serial.print("0");
    if (v < 0x0100) Serial.print("0");
    if (v < 0x0010) Serial.print("0");

    Serial.print(v, HEX);
    Serial.print(" (");
    Serial.print(v, BIN);
    Serial.println(")");
}

// print value helper
static void printVal(const char *name, uint16_t value, const char* unit) {
    Serial.print(name);
    Serial.print(": ");
    Serial.print(value);
    Serial.print(" ");
    Serial.println(unit); 
}

// print value helper
static void printVal(const char *name, int16_t value, const char* unit) {
    Serial.print(name);
    Serial.print(": ");
    Serial.print(value);
    Serial.print(" ");
    Serial.println(unit); 
}

// print value helper
static void printVal(const char *name, float value, const char* unit) {
    Serial.print(name);
    Serial.print(": ");
    Serial.print(value);
    Serial.print(" ");
    Serial.println(unit); 
}

void setup() {
  Serial.begin(115200);
  Serial.println("START APP");

  Wire.begin();

  auto err = chg.begin();
  if (err != BQ25672::Error::OK) {
#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS    
      Serial.print("BQ25672 init failed: ");
      Serial.println(BQ25672::errorToString(err));
#else
      Serial.print("BQ25672 init failed.");
#endif
      while (1) delay(1000);
  }

  Serial.println("BQ25672 OK");
}

void loop() {
    uint8_t v8;
    uint16_t v16;
    uint32_t v32;
    int16_t vi16;
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API
    float vf;
#endif    
    bool vb;

    Serial.println();
    Serial.println("---- Configuration / limits ----");
    
// --- MIN_SYS_V (REG 0x00) - Minimal System Voltage ---
    if (chg.getMinSystemVoltageRaw(v8))   printReg("MIN_SYS_V", v8); else Serial.println("REG MIN_SYS_V (getMinSystemVoltageRaw): read error ");
    if (chg.getMinSystemVoltage_mV(v16)) printVal("MIN_SYS_V", v16, "mV"); else Serial.println("VAL MIN_SYS_V (getMinSystemVoltage_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_AP    
    if (chg.getMinSystemVoltage_V(vf))   printVal("MIN_SYS_V", vf, "V"); else Serial.println("VAL MIN_SYS_V (getMinSystemVoltage_V): read error ");
#endif 
    Serial.println();

// --- CHG_VLIM (REG 0x01) - Charge Voltage Limit ---
    // VREG_10:0: 0 mV offset, 10 mV step, range 3000..18800 mV, clamped low.
    if (chg.getChargeVoltageLimitRaw(v16)) printReg("CHG_VLIM", v16); else Serial.println("REG CHG_VLIM (getChargeVoltageLimitRaw): read error ");
    if (chg.getChargeVoltageLimit_mV(v16)) printVal("CHG_VLIM", v16, "mV"); else Serial.println("VAL CHG_VLIM (getChargeVoltageLimit_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getChargeVoltageLimit_V(vf)) printVal("CHG_VLIM", vf, "V"); else Serial.println("VAL CHG_VLIM (getChargeVoltageLimit_V): read error ");
#endif 

    Serial.println();
    
// --- CHG_ILIM (REG 0x03) - Charge Current Limit ---
    // ICHG_8:0: 0 mA offset, 10 mA step, range 50..3000 mA, clamped low.
    if (chg.getChargeCurrentLimitRaw(v16)) printReg("CHG_ILIM", v16); else Serial.println("REG CHG_ILIM (getChargeCurrentLimitRaw): read error ");
    if (chg.getChargeCurrentLimit_mA(v16)) printVal("CHG_ILIM", v16, "mA"); else Serial.println("VAL CHG_ILIM (getChargeCurrentLimit_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getChargeCurrentLimit_A(vf)) printVal("CHG_ILIM", vf, "A"); else Serial.println("VAL CHG_ILIM (getChargeCurrentLimit_A): read error ");
#endif 

    Serial.println();

// --- IN_VLIM (REG 0x05) - Input Voltage Limit ---
    // VINDPM_7:0: 0 mV offset, 100 mV step, range 3600..22000 mV, clamped low.
    // Note: This register is not reset by REG_RST/WATCHDOG and may change on adapter plug/unplug.  
    if (chg.getInputVoltageLimitRaw(v8))  printReg("IN_VLIM (VINDPM)", v8); else Serial.println("REG IN_VLIM (VINDPM) (getInputVoltageLimitRaw): read error ");
    if (chg.getInputVoltageLimit_mV(v16)) printVal("IN_VLIM (VINDPM)", v16, "mV"); else Serial.println("VAL IN_VLIM (VINDPM) (getInputVoltageLimit_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getInputVoltageLimit_V(vf)) printVal("IN_VLIM (VINDPM)", vf, "V"); else Serial.println("VAL IN_VLIM (VINDPM) (getInputVoltageLimit_V): read error ");
#endif 

    Serial.println();

// --- IN_ILIM (REG 0x06) - Input Current Limit ---
    // IINDPM_8:0: 0 mA offset, 10 mA step, range 100..3300 mA, clamped low.
    if (chg.getInputCurrentLimitRaw(v16))  printReg("IN_ILIM", v16); else Serial.println("REG IN_ILIM (getInputCurrentLimitRaw): read error ");
    if (chg.getInputCurrentLimit_mA(v16))  printVal("IN_ILIM", v16, "mA"); else Serial.println("VAL IN_ILIM (getInputCurrentLimit_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getInputCurrentLimit_A(vf))  printVal("IN_ILIM", vf, "A"); else Serial.println("VAL IN_ILIM (getInputCurrentLimit_A): read error ");
#endif 

    Serial.println();

// --- PRECHG_CTRL (REG 0x08) - Precharge Control ---
    if (chg.getPrechargeControlRaw(v8))  printReg("PRECHG_CTRL", v8); else Serial.println("REG PRECHG_CTRL (getPrechargeControlRaw): read error ");

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS
    // [7:6] VBAT_LOWV_1:0 - Precharge->Fast charge threshold as ratio of VREG
    BQ25672::PrechargeVbatThreshold thr;
    if (chg.getPrechargeVbatThreshold(thr)) {
        Serial.print("PRECHG_CTRL VBAT_LOWV_1 threshold: "); Serial.println(BQ25672::prechargeThresholdToString(thr));
    } else Serial.println("VAL PRECHG_CTRL (getPrechargeVbatThreshold): read error ");
#endif    

    // [5:0] IPRECHG_5:0  - Precharge current limit (40 mA step), range 40..2000 mA, clamped low.
    if (chg.getPrechargeCurrentLimit_mA(v16))  printVal("PRECHG_CTRL", v16, "mA"); else Serial.println("VAL PRECHG_CTRL (getPrechargeCurrentLimit_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getPrechargeCurrentLimit_A(vf))  printVal("PRECHG_CTRL", vf, "A"); else Serial.println("VAL PRECHG_CTRL (getPrechargeCurrentLimit_A): read error ");
#endif 

    Serial.println();

// --- TERM_CTRL (REG 0x09) - Termination Control ---   
    // [4:0] ITERM_4:0    - Termination current (40 mA step), range 40..1000 mA, clamped low.
    if (chg.getTerminationControlRaw(v8))  printReg("TERM_CTRL", v8); else Serial.println("REG TERM_CTRL (getTerminationControlRaw): read error ");
    if (chg.getTerminationCurrent_mA(v16))  printVal("TERM_CTRL", v16, "mA"); else Serial.println("VAL TERM_CTRL (getTerminationCurrent_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getTerminationCurrent_A(vf))  printVal("TERM_CTRL", vf, "A"); else Serial.println("VAL TERM_CTRL (getTerminationCurrent_A): read error ");
#endif 

    // [5]   STOP_WD_CHG  - Watchdog expiration sets EN_CHG=0 when set
    if (chg.getStopWatchdogCharge(vb)) {
        Serial.print("STOP_WD_CHG: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL STOP_WD_CHG (getStopWatchdogCharge): read error ");

    Serial.println();

// --- RECHG_CTRL (REG 0x0A) - Re-charge Control ---                 
    if (chg.getRechargeControlRaw(v8))  printReg("RECHG_CTRL", v8); else Serial.println("REG RECHG_CTRL (getRechargeControlRaw): read error ");

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS
    // [7:6] CELL_1:0   - Battery cell count (1S..4S)
    BQ25672::CellCount cells;
    if (chg.getCellCount(cells)) {
        Serial.print("CELL: ");
        Serial.println(chg.cellToString(cells));
    } else Serial.println("REG RECHG_CTRL (getCellCount): read error ");

    // [5:4] TRECHG_1:0 - Battery recharge deglitch time
    BQ25672::RechargeDeglitch dg;
    if (chg.getRechargeDeglitch(dg)) {
        Serial.print("TRECHG: ");
        Serial.println(chg.rechgDeglitchToString(dg));
    } else Serial.println("REG RECHG_CTRL (getRechargeDeglitch): read error ");
#endif

    // [3:0] VRECHG_3:0 - Recharge threshold offset below VREG - Range 50..800 mV, offset 50 mV, step 50 mV.
    if (chg.getRechargeThresholdOffset_mV(v16))  printVal("VRECHG offset", v16, "mV"); else Serial.println("VAL VRECHG offset (getRechargeThresholdOffset_mV): read error ");

    Serial.println();

// --- VOTG (REG 0x0B) - VOTG regulation ---
    // VOTG_10:0: 2800 mV offset, 10 mV step, range 2800..22000 mV, clamped high.
    if (chg.getOtgVoltageRaw(v16))  printReg("VOTG", v16); else Serial.println("REG VOTG (getOtgVoltageRaw): read error ");
    if (chg.getOtgVoltage_mV(v16))  printVal("VOTG", v16, "mV"); else Serial.println("VAL VOTG (getOtgVoltage_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getOtgVoltage_V(vf))  printVal("VOTG", vf, "V"); else Serial.println("VAL VOTG (getOtgVoltage_V): read error ");
#endif 

    Serial.println();

// --- IOTG (REG 0x0D) - IOTG regulation ---
    if (chg.getIotgControlRaw(v8))  printReg("IOTG", v8); else Serial.println("REG IOTG (getIotgControlRaw): read error ");

    // [7]   PRECHG_TMR - Pre-charge safety timer (0: 2 hrs, 1: 0.5 hrs)
    BQ25672::PrechargeSafetyTimer pt;
    if (chg.getPrechargeSafetyTimer(pt)) {
        Serial.print("PRECHG_TMR: ");
        Serial.println((pt == BQ25672::PrechargeSafetyTimer::HRS_2) ? "2 hrs" : "0.5 hrs");
    } else Serial.println("VAL PRECHG_TMR (getPrechargeSafetyTimer): read error ");
    
    // [6:0] IOTG_6:0   - OTG current limit (40 mA step), range 160..3360 mA, clamped low.
    if (chg.getOtgCurrentLimit_mA(v16))  printVal("IOTG", v16, "mA"); else Serial.println("VAL IOTG (getOtgCurrentLimit_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API          
    if (chg.getOtgCurrentLimit_A(vf))  printVal("IOTG", vf, "A"); else Serial.println("VAL IOTG (getOtgCurrentLimit_A): read error ");
#endif 

    Serial.println();

// --- TIMER_CTRL (REG 0x0E) - Timer Control ---
    if (chg.getTimerControlRaw(v8))  printReg("TIMER_CTRL", v8); else Serial.println("REG TIMER_CTRL (getTimerControlRaw): read error ");

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS
    // [7:6] TOPOFF_TMR_1:0  - Top-off timer control
    BQ25672::TopOffTimer to;
    if (chg.getTopOffTimer(to)) {
        Serial.print("TOPOFF_TMR: ");
        Serial.println(BQ25672::topOffToString(to));
    } else Serial.println("VAL TOPOFF_TMR (getTopOffTimer): read error ");
#endif

    // [5]   EN_TRICHG_TMR   - Enable trickle charge timer (fixed 1 hr)
    if (chg.getTrickleChargeTimerEnabled(vb)) {
        Serial.print("EN_TRICHG_TMR: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_TRICHG_TMR (getTrickleChargeTimerEnabled): read error ");

    // [4]   EN_PRECHG_TMR   - Enable pre-charge timer
    if (chg.getPrechargeTimerEnabled(vb)) {
        Serial.print("EN_PRECHG_TMR: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_PRECHG_TMR (getPrechargeTimerEnabled): read error ");

    // [3]   EN_CHG_TMR      - Enable fast charge timer
    if (chg.getFastChargeTimerEnabled(vb)) {
        Serial.print("EN_CHG_TMR: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_CHG_TMR (getFastChargeTimerEnabled): read error ");

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS
    // [2:1] CHG_TMR_1:0     - Fast charge timer setting
    BQ25672::FastChargeTimer ft;
    if (chg.getFastChargeTimer(ft)) {
        Serial.print("CHG_TMR: ");
        Serial.println(BQ25672::fastChgToString(ft));
    } else Serial.println("VAL CHG_TMR (getFastChargeTimer): read error ");
#endif

    // [0]   TMR2X_EN        - Slow timers by 2X during input DPM or thermal regulation
    if (chg.getTimer2xEnabled(vb)) {
        Serial.print("TMR2X_EN: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL TMR2X_EN (getTimer2xEnabled): read error ");

    Serial.println();
    Serial.println();

    Serial.println("---- Charger control ----");

// --- CHG_CTRL0 (REG 0x0F) - Charger Control 0 ---
    if (chg.getChargerControl0Raw(v8))  printReg("CHG_CTRL0", v8); else Serial.println("REG CHG_CTRL0 (getChargerControl0): read error ");

    // [7] EN_AUTO_IBATDIS - Auto battery discharging during BAT OVP fault
    if (chg.getAutoIbatDischargeEnabled(vb)) {
        Serial.print("EN_AUTO_IBATDIS: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_AUTO_IBATDIS (getAutoIbatDischargeEnabled): read error ");

    // [6] FORCE_IBATDIS   - Force battery discharging current
    if (chg.getForceIbatDischarge(vb)) {
        Serial.print("FORCE_IBATDIS: ");
        Serial.println(vb ? "ON" : "OFF");
    } else Serial.println("VAL FORCE_IBATDIS (getForceIbatDischarge): read error ");

    // [5] EN_CHG          - Charger enable
    if (chg.getChargeEnabled(vb)) {
        Serial.print("EN_CHG: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_CHG (getChargeEnabled): read error ");

    // [4] EN_ICO          - Input Current Optimizer enable
    if (chg.getIcoEnabled(vb)) {
        Serial.print("EN_ICO: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_ICO (getIcoEnabled): read error ");

    // [2] EN_HIZ          - Enable HIZ mode (also reset to 0 when adapter plugged)
    if (chg.getHizEnabled(vb)) {
        Serial.print("EN_HIZ: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_HIZ (getHizEnabled): read error ");

    // [1] EN_TERM         - Enable termination
    if (chg.getTerminationEnabled(vb)) {
        Serial.print("EN_TERM: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_TERM (getTerminationEnabled): read error ");

    Serial.println();

// --- CHG_CTRL1 (REG 0x10) - Charger Control 1 ---
    if (chg.getChargerControl1Raw(v8))  printReg("CHG_CTRL1", v8); else Serial.println("REG CHG_CTRL1 (getChargerControl1Raw): read error ");

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS
    // [5:4] VAC_OVP_1:0  - VAC OVP thresholds
    BQ25672::VacOvpThreshold ovp;
    if (chg.getVacOvpThreshold(ovp)) {
        Serial.print("VAC_OVP: ");
        Serial.println(BQ25672::vacOvpToString(ovp));
    } else Serial.println("VAL VAC_OVP (getVacOvpThreshold): read error ");

    // [2:0] WATCHDOG_2:0 - Watchdog timer settings
    BQ25672::WatchdogTimer wd;
    if (chg.getWatchdogTimer(wd)) {
        Serial.print("WATCHDOG: ");
        Serial.println(BQ25672::watchdogToString(wd));
    } else Serial.println("VAL WATCHDOG (getWatchdogTimer): read error ");
#endif

    Serial.println();

// --- CHG_CTRL2 (REG 0x11) - Charger Control 2 ---
    if (chg.getChargerControl2Raw(v8))  printReg("CHG_CTRL2", v8); else Serial.println("REG CHG_CTRL2 (getChargerControl2Raw): read error ");

    // [6]   AUTO_INDET_EN  - Automatic D+/D- detection enable on VBUS plug-in
    if (chg.getAutoDpDmDetectionEnabled(vb)) {
        Serial.print("AUTO_INDET_EN: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL AUTO_INDET_EN (getAutoDpDmDetectionEnabled): read error ");

    // [3]   HVDCP_EN       - Enable HVDCP handshake
    if (chg.getHvdcpEnabled(vb)) {
        Serial.print("HVDCP_EN: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL HVDCP_EN (getHvdcpEnabled): read error ");

    // [4]   EN_9V          - Enable 9V mode in HVDCP
    if (chg.getHvdcp9VEnabled(vb)) {
        Serial.print("EN_9V: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_9V (getHvdcp9VEnabled): read error ");

    // [5]   EN_12V         - Enable 12V mode in HVDCP
    if (chg.getHvdcp12VEnabled(vb)) {
        Serial.print("EN_12V: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_12V (getHvdcp12VEnabled): read error ");

    // [2:1] SDRV_CTRL_1:0  - SFET (ship FET) control
    BQ25672::SdrvCtrl mode;
    if (chg.getSdrvControl(mode)) {
        Serial.print("SDRV_CTRL: ");
        Serial.println(static_cast<uint8_t>(mode));
    } else Serial.println("VAL SDRV_CTRL (getSdrvControl): read error ");

    // [0]   SDRV_DLY       - Delay for SDRV_CTRL action (0: add 10s delay, 1: no delay)
    bool no_delay;
    if (chg.getSdrvDelayNo10s(no_delay)) {
        Serial.print("SDRV_DLY (no 10s): ");
        Serial.println(no_delay ? "YES" : "NO");
    } else Serial.println("VAL SDRV_DLY (getSdrvDelayNo10s): read error ");

    Serial.println();

// --- CHG_CTRL3 (REG 0x12) - Charger Control 3 ---
    if (chg.getChargerControl3Raw(v8))  printReg("CHG_CTRL3", v8); else Serial.println("REG CHG_CTRL3 (getChargerControl3Raw): read error ");

    // [6] EN_OTG       - OTG enable
    if (chg.getOtgEnabled(vb)) {
        Serial.print("EN_OTG: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_OTG (getOtgEnabled): read error ");

    // [5] PFM_OTG_DIS  - Disable PFM in OTG mode (0: enable PFM, 1: disable PFM)
    if (chg.getPfmOtgDisabled(vb)) {
        Serial.print("PFM_OTG_DIS: ");
        Serial.println(vb ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL PFM_OTG_DIS (getPfmOtgDisabled): read error ");

    // [4] PFM_FWD_DIS  - Disable PFM in forward mode (0: enable PFM, 1: disable PFM)
    if (chg.getPfmForwardDisabled(vb)) {
        Serial.print("PFM_FWD_DIS: ");
        Serial.println(vb ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL PFM_FWD_DIS (getPfmForwardDisabled): read error ");

    // [3] WKUP_DLY     - Ship mode wake-up delay (0: 1s, 1: 15ms)
    if (chg.getWakeupDelay15ms(vb)) {
        Serial.print("WKUP_DLY: ");
        Serial.println(vb ? "15ms" : "1s");
    } else Serial.println("VAL WKUP_DLY (getWakeupDelay15ms): read error ");

    // [2] DIS_LDO      - Disable BATFET LDO mode in pre-charge stage (0: enable, 1: disable)
    if (chg.getBatfetLdoDisabled(vb)) {
        Serial.print("DIS_LDO: ");
        Serial.println(vb ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL DIS_LDO (getBatfetLdoDisabled): read error ");

    // [1] DIS_OTG_OOA  - Disable OOA in OTG mode (0: enable, 1: disable)
    if (chg.getOoaOtgDisabled(vb)) {
        Serial.print("DIS_OTG_OOA: ");
        Serial.println(vb ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL DIS_OTG_OOA (getOoaOtgDisabled): read error ");

    // [0] DIS_FWD_OOA  - Disable OOA in forward mode (0: enable, 1: disable)
    if (chg.getOoaForwardDisabled(vb)) {
        Serial.print("DIS_FWD_OOA: ");
        Serial.println(vb ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL DIS_FWD_OOA (getOoaForwardDisabled): read error ");

    Serial.println();

// --- CHG_CTRL4 (REG 0x13) - Charger Control 4 ---
    if (chg.getChargerControl4Raw(v8))  printReg("CHG_CTRL4", v8); else Serial.println("REG CHG_CTRL4 (getChargerControl4Raw): read error ");

    // [6] EN_ACDRV1        - External ACFET1-RBFET1 gate driver control (may be locked at 0)
    if (chg.getAcdrv1Enabled(vb)) { 
        Serial.print("EN_ACDRV1: "); 
        Serial.println(vb ? "ON" : "OFF"); 
    } else Serial.println("VAL EN_ACDRV1 (getAcdrv1Enabled): read error ");

    // [7] EN_ACDRV2        - External ACFET2-RBFET2 gate driver control (may be locked at 0)
    if (chg.getAcdrv2Enabled(vb)) { 
        Serial.print("EN_ACDRV2: "); 
        Serial.println(vb ? "ON" : "OFF"); 
    } else Serial.println("VAL EN_ACDRV2 (getAcdrv2Enabled): read error ");

    // [5] PWM_FREQ         - Switching frequency selection (0: 1.5 MHz, 1: 750 kHz)
    BQ25672::PwmFrequency pf;
    if (chg.getPwmFrequency(pf)) {
        Serial.print("PWM_FREQ: ");
        Serial.println(pf == BQ25672::PwmFrequency::MHz1_5 ? "1.5 MHz" : "750 kHz");
    } else Serial.println("VAL PWM_FREQ (getPwmFrequency): read error ");

    // [4] DIS_STAT         - Disable STAT pin output (0: enable STAT, 1: disable STAT)
    if (chg.getStatPinDisabled(vb)) { 
        Serial.print("DIS_STAT: "); 
        Serial.println(vb ? "YES" : "NO"); 
    } else Serial.println("VAL DIS_STAT (getStatPinDisabled): read error ");

    // [3] DIS_VSYS_SHORT   - Disable forward mode VSYS short hiccup protection (0: enable, 1: disable)
    if (chg.getVsysShortProtectionDisabled(vb)) { 
        Serial.print("DIS_VSYS_SHORT: "); 
        Serial.println(vb ? "YES" : "NO"); 
    } else Serial.println("VAL DIS_VSYS_SHORT (getVsysShortProtectionDisabled): read error ");

    // [2] DIS_VOTG_UVP     - Disable OTG mode VOTG UVP hiccup protection (0: enable, 1: disable)
    if (chg.getVotgUvpProtectionDisabled(vb)) { 
        Serial.print("DIS_VOTG_UVP: "); 
        Serial.println(vb ? "YES" : "NO"); 
    } else Serial.println("VAL DIS_VOTG_UVP (getVotgUvpProtectionDisabled): read error ");

    // [0] EN_IBUS_OCP      - Enable IBUS_OCP in forward mode
    if (chg.getIbusOcpEnabled(vb)) { 
        Serial.print("EN_IBUS_OCP: "); 
        Serial.println(vb ? "ENABLED" : "DISABLED"); 
    } else Serial.println("VAL EN_IBUS_OCP (getIbusOcpEnabled): read error ");

    Serial.println();

// --- CHG_CTRL5 (REG 0x14) - Charger Control 5 ---
    if (chg.getChargerControl5Raw(v8))  printReg("CHG_CTRL5", v8); else Serial.println("REG CHG_CTRL5 (getChargerControl5Raw): read error ");

    // [7]   SFET_PRESENT   - Ship FET populated indicator (enables ship-FET related features)
    // Note: If SFET_PRESENT=0, some ship-FET related bits in other registers may be locked to 0.
    if (chg.getShipFetPresent(vb)) {
        Serial.print("SFET_PRESENT: ");
        Serial.println(vb ? "YES" : "NO");
    } else Serial.println("VAL SFET_PRESENT (getShipFetPresent): read error ");

    // [5]   EN_IBAT        - IBAT discharge current sensing enable
    if (chg.getIbatDischargeSensingEnabled(vb)) {
        Serial.print("EN_IBAT: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_IBAT (getIbatDischargeSensingEnabled): read error ");

#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS
    // [4:3] IBAT_REG_1:0   - Battery discharging current regulation in OTG mode
    BQ25672::IbatRegOtg ir;
    if (chg.getIbatRegulationOtg(ir)) {
        Serial.print("IBAT_REG (OTG): ");
        Serial.println(BQ25672::ibatRegToString(ir));
    } else Serial.println("VAL IBAT_REG (getIbatRegulationOtg): read error ");
#endif

    // [2]   EN_IINDPM      - Enable internal IINDPM regulation
    if (chg.getInternalIindpmEnabled(vb)) {
        Serial.print("EN_IINDPM: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_IINDPM (getInternalIindpmEnabled): read error ");

    // [1]   EN_EXTILIM     - Enable external ILIM_HIZ pin input current regulation
    if (chg.getExternalIlimEnabled(vb)) {
        Serial.print("EN_EXTILIM: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_EXTILIM (getExternalIlimEnabled): read error ");

    // [0]   EN_BATOC       - Enable battery discharging current OCP
    if (chg.getBatteryDischargeOcpEnabled(vb)) {
        Serial.print("EN_BATOC: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_BATOC (getBatteryDischargeOcpEnabled): read error ");

    Serial.println();

// --- MPPT / temperature / NTC ---

// --- MPPT_CTRL (REG 0x15) ---
    if (chg.getMpptControlRaw(v8))  printReg("MPPT_CTRL", v8); else Serial.println("REG MPPT_CTRL (getMpptControlRaw): read error ");

    // [0]   EN_MPPT      - Enable MPPT VOC measurement
    if (chg.getMpptEnabled(vb)) {
        Serial.print("EN_MPPT: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_MPPT (getMpptEnabled): read error ");

#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API   
    // [7:5] VOC_PCT_2:0  - VINDPM as a percentage of VBUS open-circuit voltage (VOC)
    if (chg.getVocPctFactor(vf)) {
        Serial.print("VOC_PCT: ");
        Serial.print(vf * 100.0f, 2);
        Serial.println(" %");
    } else Serial.println("VAL VOC_PCT (getVocPctFactor): read error ");
#endif 

    // [4:3] VOC_DLY_1:0  - Delay before VOC measurement after converter stops switching
    if (chg.getVocDelay_ms(v32)) {
        Serial.print("VOC_DLY: ");
        Serial.print(v32);
        Serial.println(" ms");
    } else Serial.println("VAL VOC_DLY (getVocDelay_ms): read error ");

    // [2:1] VOC_RATE_1:0 - Interval between VOC measurements
    if (chg.getVocRate_s(v32)) {
        Serial.print("VOC_RATE: ");
        Serial.print(v32);
        Serial.println(" s");
    } else Serial.println("VAL VOC_RATE (getVocRate_s): read error ");

    Serial.println();

// --- TEMP_CTRL (REG 0x16) - Temperature Control ---
    if (chg.getTemperatureControlRaw(v8))  printReg("TEMP_CTRL", v8); else Serial.println("REG TEMP_CTRL (getTemperatureControlRaw): read error ");

    // [7:6] TREG_1:0    - Thermal regulation thresholds
    if (chg.getThermalRegThreshold_C(v16)) {
        Serial.print("TREG: ");
        Serial.print(v16);
        Serial.println(" C");
    } else Serial.println("VAL EN_MPPT (getMpptEnabled): read error ");

    // [5:4] TSHUT_1:0   - Thermal shutdown thresholds
    if (chg.getThermalShutdownThreshold_C(v16)) {
        Serial.print("TSHUT: ");
        Serial.print(v16);
        Serial.println(" C");
    } else Serial.println("VAL EN_MPPT (getMpptEnabled): read error ");

    // [3]   VBUS_PD_EN  - Enable VBUS pull-down resistor (6k Ohm)
    if (chg.getVbusPullDownEnabled(vb)) {
        Serial.print("VBUS_PD_EN: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_MPPT (getMpptEnabled): read error ");

    // [2]   VAC1_PD_EN  - Enable VAC1 pull-down resistor
    if (chg.getVac1PullDownEnabled(vb)) {
        Serial.print("VAC1_PD_EN: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_MPPT (getMpptEnabled): read error ");

    // [1]   VAC2_PD_EN  - Enable VAC2 pull-down resistor
    if (chg.getVac2PullDownEnabled(vb)) {
        Serial.print("VAC2_PD_EN: ");
        Serial.println(vb ? "ENABLED" : "DISABLED");
    } else Serial.println("VAL EN_MPPT (getMpptEnabled): read error ");

    Serial.println();

// --- NTC_CTRL0 (REG 0x17) - NTC Control 0 ---
    if (chg.getNtcControl0Raw(v8))  printReg("NTC_CTRL0", v8); else Serial.println("REG NTC_CTRL0 (getNtcControl0Raw): read error ");

    // [7:5] JEITA_VSET_2:0   - JEITA high temp (TWARN–THOT) charge voltage setting
    BQ25672::JeitaVsetHigh vset;
    if (chg.getJeitaVsetHigh(vset)) {
        Serial.print("JEITA_VSET (high): ");
        Serial.println(static_cast<uint8_t>(vset));
    } else Serial.println("VAL JEITA_VSET (getJeitaVsetHigh): read error ");

    // [4:3] JEITA_ISETH_1:0  - JEITA high temp (TWARN–THOT) charge current setting
    BQ25672::JeitaIsetHigh ih;
    if (chg.getJeitaIsetHigh(ih)) {
        Serial.print("JEITA_ISETH (high): ");
        Serial.println(static_cast<uint8_t>(ih));
    } else Serial.println("VAL JEITA_ISETH (getJeitaIsetHigh): read error ");

    // [2:1] JEITA_ISETC_1:0  - JEITA low temp (TCOLD–TCOOL) charge current setting
    BQ25672::JeitaIsetCold ic;
    if (chg.getJeitaIsetCold(ic)) {
        Serial.print("JEITA_ISETC (cold): ");
        Serial.println(static_cast<uint8_t>(ic));
    } else Serial.println("VAL JEITA_ISETC (getJeitaIsetCold): read error ");

    Serial.println();

// --- NTC_CTRL1 (REG 0x18) - NTC Control 1 ---
    if (chg.getNtcControl1Raw(v8))  printReg("NTC_CTRL1", v8); else Serial.println("REG NTC_CTRL1 (getNtcControl1Raw): read error ");

    // [7:6] TS_COOL_1:0 - JEITA VT2 rising threshold (%REGN), approx temp depends on NTC network
    if (chg.getTsCoolApprox_C(vi16))  printVal("TS_COOL approx", vi16, "C"); else Serial.println("VAL TS_COOL approx (getTsCoolApprox_C): read error ");
    
    // [5:4] TS_WARM_1:0 - JEITA VT3 falling threshold (%REGN), approx temp depends on NTC network
    if (chg.getTsWarmApprox_C(vi16))  printVal("TS_WARM approx", vi16, "C"); else Serial.println("VAL TS_WARM approx (getTsWarmApprox_C): read error ");

    // [3:2] BHOT_1:0    - OTG mode TS HOT temperature threshold
    if (chg.getOtgHotThreshold_C(vi16, vb)) {
        Serial.print("OTG HOT: ");
        if (vb) Serial.println("Disabled");
        else { Serial.print(vi16); Serial.println(" C"); }
    } else Serial.println("VAL OTG HOT (getOtgHotThreshold_C): read error ");

    // [1]   BCOLD       - OTG mode TS COLD temperature threshold
    BQ25672::OtgColdThreshold cold;
    if (chg.getOtgColdThreshold(cold)) {
        Serial.print("OTG COLD: ");
        Serial.println(cold == BQ25672::OtgColdThreshold::Cneg10 ? "-10 C" : "-20 C");
    } else Serial.println("VAL OTG COLD (getOtgColdThreshold): read error ");

    // [0]   TS_IGNORE   - Ignore TS feedback (TS always considered good)
    if (chg.getTsIgnoreEnabled(vb)) {
        Serial.print("TS_IGNORE: ");
        Serial.println(vb ? "YES" : "NO");
    } else Serial.println("VAL TS_IGNORE (getTsIgnoreEnabled): read error ");

#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API   
// --- ICO_ILIM (REG 0x19) - ICO Current Limit ---
    // ICO_ILIM_8:0 (read-only): Input current limit obtained from ICO or ILIM_HIZ pin setting
    // 0 mA offset, 10 mA step, range 100..3300 mA, clamped low.
    if (chg.getIcoInputCurrentLimit_mA(v16))  printVal("ICO_ILIM", v16, "mA"); else Serial.println("VAL ICO_ILIM (getIcoInputCurrentLimit_mA): read error ");
    if (chg.getIcoInputCurrentLimit_A(vf))  printVal("ICO_ILIM", vf, "A"); else Serial.println("VAL ICO_ILIM (getIcoInputCurrentLimit_A): read error ");
#endif 

    Serial.println();
    Serial.println();

    Serial.println("---- Status ----");

// --- STAT0 (REG 0x1B) - Charger Status 0 ---
    if (chg.getStatus0Raw(v8))  printReg("STAT0", v8); else Serial.println("REG STAT0 (getStatus0Raw): read error ");    

    BQ25672::Stat0 s0;
    if (chg.getStatus0(s0)) {
        Serial.println("STAT0 decoded:");
        Serial.print("  Power good (PG): "); Serial.println(s0.power_good ? "YES" : "NO");                      // [3] PG_STAT              - Power good
        Serial.print("  VBUS present:    "); Serial.println(s0.vbus_present ? "YES" : "NO");                    // [0] VBUS_PRESENT_STAT    - VBUS present
        Serial.print("  VAC1 present:    "); Serial.println(s0.vac1_present ? "YES" : "NO");                    // [1] AC1_PRESENT_STAT     - VAC1 present
        Serial.print("  VAC2 present:    "); Serial.println(s0.vac2_present ? "YES" : "NO");                    // [2] AC2_PRESENT_STAT     - VAC2 present
        Serial.print("  WD expired:      "); Serial.println(s0.watchdog_expired ? "YES" : "NO");                // [5] WD_STAT              - Watchdog timer expired
        Serial.print("  IINDPM/IOTG:     "); Serial.println(s0.iindpm_or_iotg ? "IN REGULATION" : "NORMAL");    // [7] IINDPM_STAT          - In IINDPM regulation (forward) / IOTG regulation (OTG)
        Serial.print("  VINDPM/VOTG:     "); Serial.println(s0.vindpm_or_votg ? "IN REGULATION" : "NORMAL");    // [6] VINDPM_STAT          - In VINDPM regulation (forward) / VOTG regulation (OTG)
    } else Serial.println("VAL STAT0 (getStatus0): read error ");  

    Serial.println();

// --- STAT1 (REG 0x1C) ---
    if (chg.getStatus1Raw(v8))  printReg("STAT1", v8); else Serial.println("REG STAT1 (getStatus1Raw): read error ");  
    
    BQ25672::Stat1 s1;
    if (chg.getStatus1(s1)) {
        Serial.println("STAT1 decoded:"); 
#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS        
        Serial.print("  CHG_STAT:  "); Serial.println(BQ25672::chargeStatusToString(s1.chg_status));    // [7:5] CHG_STAT_2:0     - Charge status
        Serial.print("  VBUS_STAT: "); Serial.println(BQ25672::vbusStatusToString(s1.vbus_status));     // [4:1] VBUS_STAT_3:0    - VBUS status
#endif      
        Serial.print("  BC1.2 done: "); Serial.println(s1.bc12_done ? "YES" : "NO");                    // [0]   BC1_2_DONE_STAT  - BC1.2 / non-standard detection done
    } else Serial.println("VAL STAT1 (getStatus1): read error ");  

    Serial.println();

// --- STAT2 (REG 0x1D) ---
    if (chg.getStatus2Raw(v8))  printReg("STAT2", v8); else Serial.println("REG STAT2 (getStatus2Raw): read error ");  

    BQ25672::Stat2 s2;
    if (chg.getStatus2(s2)) {
        Serial.println("STAT2 decoded:");
#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS        
        Serial.print("  ICO_STAT: "); Serial.println(BQ25672::icoStatusToString(s2.ico_status));                    // [7:6] ICO_STAT_1:0       - ICO status
#endif        
        Serial.print("  TREG_STAT (thermal regulation): "); Serial.println(s2.thermal_regulation ? "YES" : "NO");   // [2]   TREG_STAT          - Thermal regulation active
        Serial.print("  DPDM_STAT (D+/D- ongoing): "); Serial.println(s2.dpdm_ongoing ? "YES" : "NO");              // [1]   DPDM_STAT          - D+/D- detection ongoing
        Serial.print("  VBAT present: "); Serial.println(s2.vbat_present ? "YES" : "NO");                           // [0]   VBAT_PRESENT_STAT  - Battery present (VBAT > VBAT_UVLOZ)
    } else Serial.println("VAL STAT2 (getStatus2): read error ");  

    Serial.println();

// --- STAT3 (REG 0x1E) ---
    if (chg.getStatus3Raw(v8))  printReg("STAT3", v8); else Serial.println("REG STAT3 (getStatus3Raw): read error ");  

    BQ25672::Stat3 s3;
    if (chg.getStatus3(s3)) {
        Serial.println("STAT3 decoded:");
        Serial.print("  ACRB1 placed: "); Serial.println(s3.acrb1_placed ? "YES" : "NO");                               // [6] ACRB1_STAT        - ACFET1-RBFET1 placed
        Serial.print("  ACRB2 placed: "); Serial.println(s3.acrb2_placed ? "YES" : "NO");                               // [7] ACRB2_STAT        - ACFET2-RBFET2 placed
        Serial.print("  ADC done (one-shot): "); Serial.println(s3.adc_done ? "YES" : "NO");                            // [5] ADC_DONE_STAT     - ADC conversion complete (one-shot mode only)
        Serial.print("  VSYSMIN regulation (VBAT < VSYSMIN): "); Serial.println(s3.vsysmin_regulation ? "YES" : "NO");  // [4] VSYS_STAT         - VSYSMIN regulation active (VBAT < VSYSMIN)
        Serial.print("  Fast charge timer expired: "); Serial.println(s3.chg_timer_expired ? "YES" : "NO");             // [3] CHG_TMR_STAT      - Fast charge safety timer expired
        Serial.print("  Trickle timer expired:     "); Serial.println(s3.trickle_timer_expired ? "YES" : "NO");         // [2] TRICHG_TMR_STAT   - Trickle charge safety timer expired
        Serial.print("  Pre-charge timer expired:  "); Serial.println(s3.precharge_timer_expired ? "YES" : "NO");       // [1] PRECHG_TMR_STAT   - Pre-charge safety timer expired
    } else Serial.println("VAL STAT3 (getStatus3): read error ");  

    Serial.println();

// --- STAT4 (REG 0x1F) ---
    if (chg.getStatus4Raw(v8))  printReg("STAT4", v8); else Serial.println("REG STAT4 (getStatus4Raw): read error ");      

    BQ25672::Stat4 s4;
    if (chg.getStatus4(s4)) {
        Serial.println("STAT4 decoded:");
        Serial.print("  VBAT too low for OTG: "); Serial.println(s4.vbat_otg_too_low ? "YES" : "NO");   // [4] VBATOTG_LOW_STAT - Battery too low to enable OTG
        auto range = chg.getTsRangeFromStat4(s4);
#if defined(BQ25672_ENABLE_STRINGS) && BQ25672_ENABLE_STRINGS        
        Serial.print("  TS range: "); Serial.println(BQ25672::tsRangeToString(range));
#endif        
        Serial.print("  TS_COLD: "); Serial.println(s4.ts_cold ? "1" : "0");                            // [3] TS_COLD_STAT     - TS in cold range
        Serial.print("  TS_COOL: "); Serial.println(s4.ts_cool ? "1" : "0");                            // [2] TS_COOL_STAT     - TS in cool range
        Serial.print("  TS_WARM: "); Serial.println(s4.ts_warm ? "1" : "0");                            // [1] TS_WARM_STAT     - TS in warm range
        Serial.print("  TS_HOT:  "); Serial.println(s4.ts_hot  ? "1" : "0");                            // [0] TS_HOT_STAT      - TS in hot range
    } else Serial.println("VAL STAT4 (getStatus4): read error ");

    Serial.println();
    Serial.println();

// --- Fault status ---
    Serial.println("---- Fault / flags ----");

// --- FAULT0 (REG 0x20) - FAULT Status 0 ---
    if (chg.getFault0Raw(v8))  printReg("FAULT0", v8); else Serial.println("REG FAULT0 (getFault0Raw): read error ");         

    BQ25672::Fault0 f0;
    if (chg.getFault0(f0)) {
        Serial.println("FAULT0 decoded:");
        if (!chg.anyFault0Active(f0)) {
            Serial.println("  No FAULT0 conditions active.");
        } else {
            if (f0.ibat_regulation) Serial.println("  IBAT_REG_STAT: Battery discharge current regulation active");
            if (f0.vbus_ovp)        Serial.println("  VBUS_OVP_STAT: VBUS over-voltage protection active");
            if (f0.vbat_ovp)        Serial.println("  VBAT_OVP_STAT: VBAT over-voltage protection active");
            if (f0.ibus_ocp)        Serial.println("  IBUS_OCP_STAT: IBUS over-current protection active");
            if (f0.ibat_ocp)        Serial.println("  IBAT_OCP_STAT: IBAT over-current protection active");
            if (f0.conv_ocp)        Serial.println("  CONV_OCP_STAT: Converter over-current protection active");
            if (f0.vac2_ovp)        Serial.println("  VAC2_OVP_STAT: VAC2 over-voltage protection active");
            if (f0.vac1_ovp)        Serial.println("  VAC1_OVP_STAT: VAC1 over-voltage protection active");
        }
    } else Serial.println("VAL FAULT0 (getFault0): read error ");

    Serial.println();

// --- FAULT1 (REG 0x21) ---
    if (chg.getFault1Raw(v8))  printReg("FAULT1", v8); else Serial.println("REG FAULT1 (getFault1Raw): read error ");   

    BQ25672::Fault1 f1;
    if (chg.getFault1(f1)) {
        Serial.println("FAULT1 decoded:");
        if (!chg.anyFault1Active(f1)) {
            Serial.println("  No FAULT1 conditions active.");
        } else {
            if (f1.vsys_short) Serial.println("  VSYS_SHORT_STAT: VSYS short circuit protection");
            if (f1.vsys_ovp)   Serial.println("  VSYS_OVP_STAT: VSYS over-voltage protection");
            if (f1.otg_ovp)    Serial.println("  OTG_OVP_STAT: OTG over-voltage protection");
            if (f1.otg_uvp)    Serial.println("  OTG_UVP_STAT: OTG under-voltage protection");
            if (f1.tshut)      Serial.println("  TSHUT_STAT: Thermal shutdown active");
        }
    } else Serial.println("VAL FAULT1 (getFault1): read error ");

    Serial.println();
// --- Charger flags ---

// --- FLAG0 (REG 0x22) ---
    if (chg.getFlag0Raw(v8))  printReg("FLAG0", v8); else Serial.println("REG FLAG0 (getFlag0Raw): read error "); 

    BQ25672::Flag0 fl0;
    if (chg.getFlag0(fl0)) {
        Serial.println("FLAG0 decoded:");

        if (!chg.anyFlag0Active(fl0)) {
            Serial.println("  No FLAG0 events.");
        } else {
            if (fl0.iindpm)              Serial.println("  IINDPM_FLAG: IINDPM/IOTG rising edge");
            if (fl0.vindpm)              Serial.println("  VINDPM_FLAG: VINDPM/VOTG rising edge");
            if (fl0.watchdog)            Serial.println("  WD_FLAG: Watchdog expired event");
            if (fl0.poor_source)         Serial.println("  POORSRC_FLAG: Poor source event");
            if (fl0.power_good_change)   Serial.println("  PG_FLAG: PG status changed");
            if (fl0.vac2_present_change) Serial.println("  AC2_PRESENT_FLAG: VAC2 present changed");
            if (fl0.vac1_present_change) Serial.println("  AC1_PRESENT_FLAG: VAC1 present changed");
            if (fl0.vbus_present_change) Serial.println("  VBUS_PRESENT_FLAG: VBUS present changed");
        }
    } else Serial.println("VAL FLAG0 (getFlag0): read error ");

    Serial.println();

// --- FLAG1 (REG 0x23) ---
    if (chg.getFlag1Raw(v8))  printReg("FLAG1", v8); else Serial.println("REG FLAG1 (getFlag1Raw): read error "); 

    BQ25672::Flag1 fl1;
    if (chg.getFlag1(fl1)) {
        Serial.println("FLAG1 decoded:");

        if (!chg.anyFlag1Active(fl1)) {
            Serial.println("  No FLAG1 events.");
        } else {
            if (fl1.charge_status_change) Serial.println("  CHG_FLAG: Charge status changed");
            if (fl1.ico_status_change) Serial.println("  ICO_FLAG: ICO status changed");
            if (fl1.vbus_status_change) Serial.println("  VBUS_FLAG: VBUS status changed");
            if (fl1.thermal_reg_event) Serial.println("  TREG_FLAG: Thermal regulation threshold event");
            if (fl1.vbat_present_change) Serial.println("  VBAT_PRESENT_FLAG: VBAT present status changed");
            if (fl1.bc12_done_change) Serial.println("  BC1.2_DONE_FLAG: BC1.2 detection status changed");
        }
    } else Serial.println("VAL FLAG1 (getFlag1): read error ");

    Serial.println();

// --- FLAG2 (REG 0x24) ---
    if (chg.getFlag2Raw(v8))  printReg("FLAG2", v8); else Serial.println("REG FLAG2 (getFlag2Raw): read error "); 

    BQ25672::Flag2 fl2;
    if (chg.getFlag2(fl2)) {
        Serial.println("FLAG2 decoded:");

        if (!chg.anyFlag2Active(fl2)) {
            Serial.println("  No FLAG2 events.");
        } else {
            if (fl2.dpdm_done)                 Serial.println("  DPDM_DONE_FLAG: D+/D- detection completed");
            if (fl2.adc_done)                  Serial.println("  ADC_DONE_FLAG: ADC conversion completed (one-shot)");
            if (fl2.vsysmin_reg_change)        Serial.println("  VSYS_FLAG: Entered/exited VSYSMIN regulation");
            if (fl2.fast_charge_timer_expired) Serial.println("  CHG_TMR_FLAG: Fast charge timer expired event");
            if (fl2.trickle_timer_expired)     Serial.println("  TRICHG_TMR_FLAG: Trickle timer expired event");
            if (fl2.precharge_timer_expired)   Serial.println("  PRECHG_TMR_FLAG: Pre-charge timer expired event");
            if (fl2.topoff_timer_expired)      Serial.println("  TOPOFF_TMR_FLAG: Top-off timer expired event");
        }
    } else Serial.println("VAL FLAG2 (getFlag2): read error ");

    Serial.println();

// --- FLAG3 (REG 0x25) ---
    if (chg.getFlag3Raw(v8))  printReg("FLAG3", v8); else Serial.println("REG FLAG3 (getFlag3Raw): read error "); 

    BQ25672::Flag3 fl3;
    if (chg.getFlag3(fl3)) {
        Serial.println("FLAG3 decoded:");

        if (!chg.anyFlag3Active(fl3)) {
            Serial.println("  No FLAG3 events.");
        } else {
            if (fl3.vbat_otg_low) Serial.println("  VBATOTG_LOW_FLAG: Battery too low for OTG");
            if (fl3.ts_cold) Serial.println("  TS_COLD_FLAG: TS crossed cold threshold (T1)");
            if (fl3.ts_cool) Serial.println("  TS_COOL_FLAG: TS crossed cool threshold (T2)");
            if (fl3.ts_warm) Serial.println("  TS_WARM_FLAG: TS crossed warm threshold (T3)");
            if (fl3.ts_hot) Serial.println("  TS_HOT_FLAG: TS crossed hot threshold (T5)");
        }
    } else Serial.println("VAL FLAG3 (getFlag3): read error ");

    Serial.println();
    Serial.println();

// --- Fault flags ---

// --- FAULT_FLAG0 (REG 0x26) ---
    if (chg.getFaultFlag0Raw(v8))  printReg("FAULT_FLAG0", v8); else Serial.println("REG FAULT_FLAG0 (getFaultFlag0Raw): read error "); 

    BQ25672::FaultFlag0 ff0;
    if (chg.getFaultFlag0(ff0)) {
        Serial.println("FAULT_FLAG0 decoded:");

        if (!chg.anyFaultFlag0Active(ff0)) {
            Serial.println("  No FAULT_FLAG0 events.");
        } else {
            if (ff0.ibat_reg) Serial.println("  IBAT_REG_FLAG: Enter/exit IBAT regulation");
            if (ff0.vbus_ovp) Serial.println("  VBUS_OVP_FLAG: Enter VBUS OVP");
            if (ff0.vbat_ovp) Serial.println("  VBAT_OVP_FLAG: Enter VBAT OVP");
            if (ff0.ibus_ocp) Serial.println("  IBUS_OCP_FLAG: Enter IBUS OCP");
            if (ff0.ibat_ocp) Serial.println("  IBAT_OCP_FLAG: Enter discharged OCP");
            if (ff0.conv_ocp) Serial.println("  CONV_OCP_FLAG: Enter converter OCP");
            if (ff0.vac2_ovp) Serial.println("  VAC2_OVP_FLAG: Enter VAC2 OVP");
            if (ff0.vac1_ovp) Serial.println("  VAC1_OVP_FLAG: Enter VAC1 OVP");
        }
    } else Serial.println("VAL FAULT_FLAG0 (getFaultFlag0): read error ");

    Serial.println();

// --- FAULT_FLAG1 (REG 0x27) ---
    if (chg.getFaultFlag1Raw(v8))  printReg("FAULT_FLAG1", v8); else Serial.println("REG FAULT_FLAG1 (getFaultFlag1Raw): read error "); 

    BQ25672::FaultFlag1 ff1;
    if (chg.getFaultFlag1(ff1)) {
        Serial.println("FAULT_FLAG1 decoded:");

        if (!chg.anyFaultFlag1Active(ff1)) {
            Serial.println("  No FAULT_FLAG1 events.");
        } else {
            if (ff1.vsys_short) Serial.println("  VSYS_SHORT_FLAG: Stop switching due to VSYS short");
            if (ff1.vsys_ovp) Serial.println("  VSYS_OVP_FLAG: Stop switching due to VSYS OVP");
            if (ff1.otg_ovp) Serial.println("  OTG_OVP_FLAG: Stop OTG due to VBUS over-voltage");
            if (ff1.otg_uvp) Serial.println("  OTG_UVP_FLAG: Stop OTG due to VBUS under-voltage");
            if (ff1.tshut) Serial.println("  TSHUT_FLAG: Thermal shutdown threshold event");
        }
    } else Serial.println("VAL FAULT_FLAG1 (getFaultFlag1): read error ");

    Serial.println();


// --- Masks ---
    Serial.println("---- Masks ----");
// --- MASK0 (REG 0x28) - Charger Mask 0 ---
    if (chg.getMask0Raw(v8))  printReg("MASK0", v8); else Serial.println("REG MASK0 (getMask0Raw): read error "); 

    // Mask bits: 0 = event produces INT pulse (unmasked), 1 = event does NOT produce INT pulse (masked)
    BQ25672::Mask0 m0;
    if (chg.getMask0(m0)) {
        Serial.println("MASK0 decoded (1=masked, 0=unmasked):");
        Serial.print("  IINDPM/IOTG: "); Serial.println(m0.iindpm_masked ? "MASKED" : "UNMASKED");          // [7] IINDPM_MASK        - Mask IINDPM/IOTG event
        Serial.print("  VINDPM/VOTG: "); Serial.println(m0.vindpm_masked ? "MASKED" : "UNMASKED");          // [6] VINDPM_MASK        - Mask VINDPM/VOTG event
        Serial.print("  WD:          "); Serial.println(m0.wd_masked ? "MASKED" : "UNMASKED");              // [5] WD_MASK            - Mask watchdog expired event
        Serial.print("  POORSRC:     "); Serial.println(m0.poor_source_masked ? "MASKED" : "UNMASKED");     // [4] POORSRC_MASK       - Mask poor source event
        Serial.print("  PG:          "); Serial.println(m0.pg_masked ? "MASKED" : "UNMASKED");              // [3] PG_MASK            - Mask PG toggle event
        Serial.print("  VAC2:        "); Serial.println(m0.vac2_present_masked ? "MASKED" : "UNMASKED");    // [2] AC2_PRESENT_MASK   - Mask VAC2 present change event
        Serial.print("  VAC1:        "); Serial.println(m0.vac1_present_masked ? "MASKED" : "UNMASKED");    // [1] AC1_PRESENT_MASK   - Mask VAC1 present change event
        Serial.print("  VBUS:        "); Serial.println(m0.vbus_present_masked ? "MASKED" : "UNMASKED");    // [0] VBUS_PRESENT_MASK  - Mask VBUS present change event
    } else Serial.println("VAL MASK0 (getMask0): read error ");

    Serial.println();


// --- MASK1 (REG 0x29) ---
    if (chg.getMask1Raw(v8))  printReg("MASK1", v8); else Serial.println("REG MASK1 (getMask1Raw): read error "); 

    // Mask bits: 0 = event produces INT pulse (unmasked), 1 = event does NOT produce INT pulse (masked)
    BQ25672::Mask1 m1;
    if (chg.getMask1(m1)) {
        Serial.println("MASK1 decoded (1=masked, 0=unmasked):");
        Serial.print("  CHG:         "); Serial.println(m1.chg_masked ? "MASKED" : "UNMASKED");             // [7] CHG_MASK           - Charge status change mask
        Serial.print("  ICO:         "); Serial.println(m1.ico_masked ? "MASKED" : "UNMASKED");             // [6] ICO_MASK           - ICO status change mask
        Serial.print("  VBUS:        "); Serial.println(m1.vbus_masked ? "MASKED" : "UNMASKED");            // [4] VBUS_MASK          - VBUS status change mask
        Serial.print("  TREG:        "); Serial.println(m1.treg_masked ? "MASKED" : "UNMASKED");            // [2] TREG_MASK          - Thermal regulation entry mask
        Serial.print("  VBAT:        "); Serial.println(m1.vbat_present_masked ? "MASKED" : "UNMASKED");    // [1] VBAT_PRESENT_MASK  - VBAT present status change mask
        Serial.print("  BC1.2 DONE:  "); Serial.println(m1.bc12_done_masked ? "MASKED" : "UNMASKED");       // [0] BC1_2_DONE_MASK    - BC1.2 detection status change mask
    } else Serial.println("VAL MASK1 (getMask1): read error ");

    Serial.println();

// --- MASK2 (REG 0x2A) ---
    if (chg.getMask2Raw(v8))  printReg("MASK2", v8); else Serial.println("REG MASK2 (getMask2Raw): read error "); 

    // Mask bits: 0 = event produces INT pulse (unmasked), 1 = event does NOT produce INT pulse (masked)
    BQ25672::Mask2 m2;
    if (chg.getMask2(m2)) {
        Serial.println("MASK2 decoded (1=masked, 0=unmasked):");
        Serial.print("  DPDM DONE:   "); Serial.println(m2.dpdm_done_masked ? "MASKED" : "UNMASKED");           // [6] DPDM_DONE_MASK     - D+/D- detection done mask
        Serial.print("  ADC DONE:    "); Serial.println(m2.adc_done_masked ? "MASKED" : "UNMASKED");            // [5] ADC_DONE_MASK      - ADC conversion done mask (one-shot mode)
        Serial.print("  VSYSMIN:     "); Serial.println(m2.vsysmin_masked ? "MASKED" : "UNMASKED");             // [4] VSYS_MASK          - VSYSMIN regulation enter/exit mask
        Serial.print("  CHG TIMER:   "); Serial.println(m2.fast_charge_timer_masked ? "MASKED" : "UNMASKED");   // [3] CHG_TMR_MASK       - Fast charge timer expire mask
        Serial.print("  TRICKLE TMR: "); Serial.println(m2.trickle_timer_masked ? "MASKED" : "UNMASKED");       // [2] TRICHG_TMR_MASK    - Trickle charge timer expire mask
        Serial.print("  PRECHG TMR:  "); Serial.println(m2.precharge_timer_masked ? "MASKED" : "UNMASKED");     // [1] PRECHG_TMR_MASK    - Pre-charge timer expire mask
        Serial.print("  TOPOFF TMR:  "); Serial.println(m2.topoff_timer_masked ? "MASKED" : "UNMASKED");        // [0] TOPOFF_TMR_MASK    - Top-off timer expire mask
    } else Serial.println("VAL MASK2 (getMask2): read error ");

    Serial.println();

// --- MASK3 (REG 0x2B) ---
    if (chg.getMask3Raw(v8))  printReg("MASK3", v8); else Serial.println("REG MASK3 (getMask3Raw): read error "); 

    // Mask bits: 0 = event produces INT pulse, 1 = event does NOT produce INT pulse (masked)
    BQ25672::Mask3 m3;
    if (chg.getMask3(m3)) {
        Serial.println("MASK3 decoded (1=masked, 0=unmasked):");
        Serial.print("  VBAT OTG LOW:"); Serial.println(m3.vbat_otg_low_masked ? " MASKED" : " UNMASKED");  // [4] VBATOTG_LOW_MASK  - VBAT too low for OTG event mask
        Serial.print("  TS COLD:     "); Serial.println(m3.ts_cold_masked ? "MASKED" : "UNMASKED");         // [3] TS_COLD_MASK      - TS crossed cold threshold (T1) mask
        Serial.print("  TS COOL:     "); Serial.println(m3.ts_cool_masked ? "MASKED" : "UNMASKED");         // [2] TS_COOL_MASK      - TS crossed cool threshold (T2) mask
        Serial.print("  TS WARM:     "); Serial.println(m3.ts_warm_masked ? "MASKED" : "UNMASKED");         // [1] TS_WARM_MASK      - TS crossed warm threshold (T3) mask
        Serial.print("  TS HOT:      "); Serial.println(m3.ts_hot_masked ? "MASKED" : "UNMASKED");          // [0] TS_HOT_MASK       - TS crossed hot threshold (T5) mask
    } else Serial.println("VAL MASK3 (getMask3): read error ");

    Serial.println();

// --- FAULT_MASK0 (REG 0x2C) ---
    if (chg.getFaultMask0Raw(v8))  printReg("FAULT_MASK0", v8); else Serial.println("REG FAULT_MASK0 (getFaultMask0Raw): read error "); 

    // Mask bits: 0 = fault event produces INT pulse, 1 = fault event does NOT produce INT pulse (masked)
    BQ25672::FaultMask0 fm0;
    if (chg.getFaultMask0(fm0)) {
        Serial.println("FAULT_MASK0 decoded (1=masked, 0=unmasked):");

        Serial.print("  IBAT REG: "); Serial.println(fm0.ibat_reg_masked ? "MASKED" : "UNMASKED");    // [7] IBAT_REG_MASK   - IBAT regulation enter/exit mask
        Serial.print("  VBUS OVP: "); Serial.println(fm0.vbus_ovp_masked ? "MASKED" : "UNMASKED");    // [6] VBUS_OVP_MASK   - VBUS OVP entry mask
        Serial.print("  VBAT OVP: "); Serial.println(fm0.vbat_ovp_masked ? "MASKED" : "UNMASKED");    // [5] VBAT_OVP_MASK   - VBAT OVP entry mask
        Serial.print("  IBUS OCP: "); Serial.println(fm0.ibus_ocp_masked ? "MASKED" : "UNMASKED");    // [4] IBUS_OCP_MASK   - IBUS OCP fault mask
        Serial.print("  IBAT OCP: "); Serial.println(fm0.ibat_ocp_masked ? "MASKED" : "UNMASKED");    // [3] IBAT_OCP_MASK   - IBAT OCP fault mask
        Serial.print("  CONV OCP: "); Serial.println(fm0.conv_ocp_masked ? "MASKED" : "UNMASKED");    // [2] CONV_OCP_MASK   - Converter OCP fault mask
        Serial.print("  VAC2 OVP: "); Serial.println(fm0.vac2_ovp_masked ? "MASKED" : "UNMASKED");    // [1] VAC2_OVP_MASK   - VAC2 OVP entry mask
        Serial.print("  VAC1 OVP: "); Serial.println(fm0.vac1_ovp_masked ? "MASKED" : "UNMASKED");    // [0] VAC1_OVP_MASK   - VAC1 OVP entry mask
    } else Serial.println("VAL FAULT_MASK0 (getFaultMask0): read error ");

    Serial.println();

// --- FAULT_MASK1 (REG 0x2D) ---
    if (chg.getFaultMask1Raw(v8))  printReg("FAULT_MASK1", v8); else Serial.println("REG FAULT_MASK1 (getFaultMask1Raw): read error "); 

    // Mask bits: 0 = fault event produces INT pulse, 1 = fault event does NOT produce INT pulse (masked)
    BQ25672::FaultMask1 fm1;
    if (chg.getFaultMask1(fm1)) {
        Serial.println("FAULT_MASK1 decoded (1=masked, 0=unmasked):");

        Serial.print("  VSYS SHORT: "); Serial.println(fm1.vsys_short_masked ? "MASKED" : "UNMASKED");      // [7] VSYS_SHORT_MASK  - VSYS short circuit fault mask
        Serial.print("  VSYS OVP:   "); Serial.println(fm1.vsys_ovp_masked ? "MASKED" : "UNMASKED");        // [6] VSYS_OVP_MASK    - VSYS over-voltage fault mask
        Serial.print("  OTG OVP:    "); Serial.println(fm1.otg_ovp_masked ? "MASKED" : "UNMASKED");         // [5] OTG_OVP_MASK     - OTG VBUS over-voltage fault mask
        Serial.print("  OTG UVP:    "); Serial.println(fm1.otg_uvp_masked ? "MASKED" : "UNMASKED");         // [4] OTG_UVP_MASK     - OTG VBUS under-voltage fault mask
        Serial.print("  TSHUT:      "); Serial.println(fm1.tshut_masked ? "MASKED" : "UNMASKED");           // [2] TSHUT_MASK       - Thermal shutdown fault mask
    } else Serial.println("VAL FAULT_MASK1 (getFaultMask1): read error ");

    Serial.println();

// --- ADC configuration ---
    Serial.println("---- ADC control ----");
// --- ADC_CTRL (REG 0x2E) ---
// --- TODO: add mapping to [5:4] ADC_SAMPLE_1:0 ---
    if (chg.getAdcCtrlRaw(v8))  printReg("ADC_CTRL", v8); else Serial.println("REG ADC_CTRL (getAdcCtrlRaw): read error "); 

    BQ25672::AdcCtrl adc;
    if (chg.getAdcCtrl(adc)) {
        Serial.println("ADC_CTRL decoded:");
        Serial.print("  ADC_EN:      "); Serial.println(adc.adc_enabled ? "1" : "0");                                           // [7]   ADC_EN          - ADC enable
        Serial.print("  ADC_RATE:    "); Serial.println(adc.rate == BQ25672::AdcRate::OneShot ? "ONE_SHOT" : "CONTINUOUS");     // [6]   ADC_RATE        - 0=continuous, 1=one-shot
        Serial.print("  ADC_SAMPLE:  "); Serial.println((uint8_t)adc.sample);                                                   // [5:4] ADC_SAMPLE_1:0  - sample speed / effective resolution
        Serial.print("  ADC_AVG:     "); Serial.println(adc.running_average ? "RUNNING_AVG" : "SINGLE");                        // [3]   ADC_AVG         - 0=single, 1=running average
        Serial.print("  ADC_AVG_INIT:"); Serial.println(adc.avg_init_new_conversion ? "NEW_CONV" : "EXISTING");                 // [2]   ADC_AVG_INIT    - 0=use existing value, 1=start with new conversion
    } else Serial.println("VAL ADC_CTRL (getAdcCtrl): read error ");

    Serial.println();

// --- ADC_DIS0 (REG 0x2F) ---
    if (chg.getAdcDis0Raw(v8))  printReg("ADC_DIS0", v8); else Serial.println("REG ADC_DIS0 (getAdcDis0Raw): read error "); 
    
    // Note: 0 = enabled, 1 = disabled
    BQ25672::AdcDis0 dis0;
    if (chg.getAdcDis0(dis0)) {
        Serial.println("ADC_DIS0 decoded (1=disabled, 0=enabled):");
        Serial.print("  IBUS: "); Serial.println(dis0.ibus_disabled ? "DISABLED" : "ENABLED");
        Serial.print("  IBAT: "); Serial.println(dis0.ibat_disabled ? "DISABLED" : "ENABLED");
        Serial.print("  VBUS: "); Serial.println(dis0.vbus_disabled ? "DISABLED" : "ENABLED");
        Serial.print("  VBAT: "); Serial.println(dis0.vbat_disabled ? "DISABLED" : "ENABLED");
        Serial.print("  VSYS: "); Serial.println(dis0.vsys_disabled ? "DISABLED" : "ENABLED");
        Serial.print("  TS:   "); Serial.println(dis0.ts_disabled   ? "DISABLED" : "ENABLED");
        Serial.print("  TDIE: "); Serial.println(dis0.tdie_disabled ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL ADC_DIS0 (getAdcDis0): read error ");

    Serial.println();

// --- ADC_DIS1 (REG 0x30) ---
    if (chg.getAdcDis1Raw(v8))  printReg("ADC_DIS1", v8); else Serial.println("REG ADC_DIS1 (getAdcDis1Raw): read error "); 

    // Note: 0 = enabled, 1 = disabled
    BQ25672::AdcDis1 dis1;
    if (chg.getAdcDis1(dis1)) {
        Serial.println("ADC_DIS1 decoded (1=disabled, 0=enabled):");

        Serial.print("  DP (D+): "); Serial.println(dis1.dp_disabled   ? "DISABLED" : "ENABLED");
        Serial.print("  DM (D-): "); Serial.println(dis1.dm_disabled   ? "DISABLED" : "ENABLED");
        Serial.print("  VAC2:    "); Serial.println(dis1.vac2_disabled ? "DISABLED" : "ENABLED");
        Serial.print("  VAC1:    "); Serial.println(dis1.vac1_disabled ? "DISABLED" : "ENABLED");
    } else Serial.println("VAL ADC_DIS1 (getAdcDis1): read error ");

    Serial.println();
    Serial.println();

// --- Measurements ---
    Serial.println("---- ADC measurements ----");

    // VBUS ADC (1 LSB = 1 mV)
    if (chg.readVbus_mV(v16)) printVal("VBUS", v16, "mV"); else Serial.println("VAL VBUS (readVbus_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API   
    if (chg.readVbus_V(vf))   printVal("VBUS", vf, "V"); else Serial.println("VAL VBUS (readVbus_V): read error ");
#endif

    // VBAT ADC (1 LSB = 1 mV)
    if (chg.readVbat_mV(v16)) printVal("VBAT", v16, "mV"); else Serial.println("VAL VBAT (readVbat_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API       
    if (chg.readVbat_V(vf))   printVal("VBAT", vf, "V"); else Serial.println("VAL VBAT (readVbat_V): read error ");
#endif

    // VSYS ADC (1 LSB = 1 mV)
    if (chg.readVsys_mV(v16)) printVal("VSYS", v16, "mV"); else Serial.println("VAL VSYS (readVsys_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API       
    if (chg.readVsys_V(vf))   printVal("VSYS", vf, "V"); else Serial.println("VAL VSYS (readVsys_V): read error ");
#endif

    // VAC1 ADC (1 LSB = 1 mV)
    if (chg.readVac1_mV(v16)) printVal("VAC1", v16, "mV"); else Serial.println("VAL VAC1 (readVac1_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API       
    if (chg.readVac1_V(vf))   printVal("VAC1", vf, "V"); else Serial.println("VAL VAC1 (readVac1_V): read error ");    
#endif

    // VAC2 ADC (1 LSB = 1 mV)
    if (chg.readVac2_mV(v16)) printVal("VAC2", v16, "mV"); else Serial.println("VAL VAC2 (readVac2_mV): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API       
    if (chg.readVac2_V(vf))   printVal("VAC2", vf, "V"); else Serial.println("VAL VAC2 (readVac2_V): read error "); 
#endif

    // IBUS ADC (1 LSB = 1 mA)
    if (chg.readIbus_mA(vi16)) printVal("IBUS", vi16, "mA"); else Serial.println("VAL IBUS (readIbus_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API       
    if (chg.readIbus_A(vf))   printVal("IBUS", vf, "A"); else Serial.println("VAL IBUS (readIbus_A): read error "); 
#endif

    // IBAT ADC (1 LSB = 1 mA)
    if (chg.readIbat_mA(vi16)) printVal("IBAT", vi16, "mA"); else Serial.println("VAL IBAT (readIbat_mA): read error ");
#if defined(BQ25672_ENABLE_FLOAT_API) && BQ25672_ENABLE_FLOAT_API       
    if (chg.readIbat_A(vf))   printVal("IBAT", vf, "A"); else Serial.println("VAL IBAT (readIbat_A): read error "); 
#endif

    Serial.println();
    Serial.println();

    Serial.println("---- Misc ----");

// --- DPDM_DRIVER (REG 0x47) ---
    if (chg.getDpdmDriverRaw(v8))  printReg("DPDM_DRIVER", v8); else Serial.println("REG DPDM_DRIVER (getDpdmDriverRaw): read error "); 

    BQ25672::DpdmDriver dpdm;
    if (chg.getDpdmDriver(dpdm)) {
        Serial.println("DPDM_DRIVER decoded:");
        Serial.print("  D+: "); Serial.println((uint8_t)dpdm.dp);    // [7:5] DPLUS_DAC_2:0   - D+ output driver level
        Serial.print("  D-: "); Serial.println((uint8_t)dpdm.dm);    // [4:2] DMINUS_DAC_2:0  - D- output driver level
    } else Serial.println("VAL DPDM_DRIVER (getDpdmDriver): read error "); 

    Serial.println();

// --- Part information ---    
    if (chg.getPartInfo(v8))  printReg("PART_INFO", v8); else Serial.println("REG PART_INFO (getPartInfo): read error "); 

    Serial.println();

    Serial.println("================================");

    delay(2000);
}


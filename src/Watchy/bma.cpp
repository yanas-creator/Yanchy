#include "bma.h"
#include "log.h"  // project ESP_LOGx -> Serial.printf (without it, the real
                  // ESP-IDF macros apply and get compiled out by the log level)

BMA423::BMA423() {
  __readRegisterFptr   = nullptr;
  __writeRegisterFptr  = nullptr;
  __delayCallBlackFptr = nullptr;
  __init               = false;
  __configured         = false;
  // __IRQ_MASK is read by isTilt()/isDoubleClick() after getINT(); if the
  // I2C read fails, getINT() leaves it untouched, so zero-init avoids
  // reading garbage (cppcheck uninitMemberVar).
  __IRQ_MASK           = 0;
  __address            = 0;
}

BMA423::~BMA423() {}

bool BMA423::begin(bma4_com_fptr_t readCallBlack,
                   bma4_com_fptr_t writeCallBlack,
                   bma4_delay_fptr_t delayCallBlack, uint8_t address) {

  if (__init || readCallBlack == nullptr || writeCallBlack == nullptr ||
      delayCallBlack == nullptr) {
    return true;
  }

  __readRegisterFptr   = readCallBlack;
  __writeRegisterFptr  = writeCallBlack;
  __delayCallBlackFptr = delayCallBlack;

  __devFptr.dev_addr       = address;
  __devFptr.interface      = BMA4_I2C_INTERFACE;
  __devFptr.bus_read       = readCallBlack;
  __devFptr.bus_write      = writeCallBlack;
  __devFptr.delay          = delayCallBlack;
  __devFptr.read_write_len = 8;
  __devFptr.resolution     = 12;
  __devFptr.feature_len    = BMA423_FEATURE_SIZE;

  // An ESP32 reset (flash, crash) restarts the firmware, but the BMA423 keeps
  // its power and its registers — step counter included. Soft-resetting it
  // here would wipe today's step count on every flash. Detect our previous
  // configuration (chip ID + step-counter enable bit) and keep the sensor as
  // is when found; only soft-reset + full config on a fresh sensor.
  uint8_t chipId = 0;
  uint8_t internalStat = 0;
  __readRegisterFptr(address, BMA4_CHIP_ID_ADDR, &chipId, 1);
  // 0x2A INTERNAL_STAT: 0x01 in the low nibble means the sensor's internal
  // firmware is loaded and running, i.e. it kept its power (USB flash with the
  // battery connected). Its registers — step counter included — are intact, so
  // skip the soft reset and the whole re-config. Any other value means a cold
  // boot (battery removed, sensor unpowered): registers are empty and a full
  // init is required.
  __readRegisterFptr(address, BMA4_INTERNAL_STAT, &internalStat, 1);
  // A fresh sensor reads 0x00 over the feature-config block; any bit set means
  // our previous configuration survived (ESP32 reset, sensor powered). The step
  // counter lives in the same registers, so keeping them keeps today's count.
  if (chipId == BMA423_CHIP_ID && (internalStat & 0x0F) == 0x01) {
    // bma423_init() would set chip_id, but we skip it here: the BMA423 wrappers
    // (getCounter included) check dev->chip_id, so carry it over from the probe.
    __devFptr.chip_id  = chipId;
    // Restore the feature-config window base address. The fresh-sensor path gets
    // it from bma4_write_config_file() -> get_feature_config_start_addr(); this
    // early-return path skips that, leaving dev->asic_data at 0. Without it, any
    // windowed feature access (resetStepCounter fast path) targets ASIC address
    // 0 instead of the real base and reads garbage. The sensor kept its power,
    // so reserved regs 0x5B/0x5C still hold the base; read them back.
    uint8_t asicLsb = 0;
    uint8_t asicMsb = 0;
    __readRegisterFptr(address, BMA4_RESERVED_REG_5B_ADDR, &asicLsb, 1);
    __readRegisterFptr(address, BMA4_RESERVED_REG_5C_ADDR, &asicMsb, 1);
    __devFptr.asic_data.asic_lsb = asicLsb & 0x0F;
    __devFptr.asic_data.asic_msb = asicMsb;
    __configured       = true;
    __init             = true;
    return true;
  }

  // Fresh sensor (battery swap): hardware counter starts at 0.
  softReset();

  __delayCallBlackFptr(20);

  if (bma423_init(&__devFptr) != BMA4_OK) {
    ESP_LOGE("BMA423", "init failed");
    return false;
  }

  if (bma423_write_config_file(&__devFptr) != BMA4_OK) {
    ESP_LOGE("BMA423", "config file write failed");
    return false;
  }

  __init = true;

  struct bma4_int_pin_config config;
  config.edge_ctrl = BMA4_LEVEL_TRIGGER;
  config.lvl       = BMA4_ACTIVE_HIGH;
  config.od        = BMA4_PUSH_PULL;
  config.output_en = BMA4_OUTPUT_ENABLE;
  config.input_en  = BMA4_INPUT_DISABLE;

  if (bma4_set_int_pin_config(&config, BMA4_INTR1_MAP, &__devFptr) != BMA4_OK) {
    ESP_LOGE("BMA423", "INT pin config failed");
    return false;
  }
  return true;
}

bool BMA423::wasAlreadyConfigured() const {
  return __configured;
}

void BMA423::softReset() {
  uint8_t reg = BMA4_RESET_ADDR;
  __writeRegisterFptr(BMA4_I2C_ADDR_PRIMARY, BMA4_RESET_SET_MASK, &reg, 1);
}

void BMA423::shutDown() {
  bma4_set_advance_power_save(BMA4_DISABLE, &__devFptr);
}

void BMA423::wakeUp() { bma4_set_advance_power_save(BMA4_ENABLE, &__devFptr); }

uint16_t BMA423::getErrorCode() {
  struct bma4_err_reg err;
  uint16_t rslt = bma4_get_error_status(&err, &__devFptr);
  return rslt;
}

uint16_t BMA423::getStatus() {
  uint8_t status;
  bma4_get_status(&status, &__devFptr);
  return status;
}

uint32_t BMA423::getSensorTime() {
  uint32_t ms;
  bma4_get_sensor_time(&ms, &__devFptr);
  return ms;
}

bool BMA423::selfTest() {
  return (BMA4_OK ==
          bma4_selftest_config(BMA4_ACCEL_SELFTEST_ENABLE_MSK, &__devFptr));
}

uint8_t BMA423::getDirection() {
  Accel acc;
  if (bma4_read_accel_xyz(&acc, &__devFptr) != BMA4_OK) {
    return 0;
  }
  uint16_t absX = abs(acc.x);
  uint16_t absY = abs(acc.y);
  uint16_t absZ = abs(acc.z);

  if ((absZ > absX) && (absZ > absY)) {
    if (acc.z > 0) {
      return DIRECTION_DISP_DOWN;
    } else {
      return DIRECTION_DISP_UP;
    }
  } else if ((absY > absX) && (absY > absZ)) {
    if (acc.y > 0) {
      return DIRECTION_RIGHT_EDGE;
    } else {
      return DIRECTION_LEFT_EDGE;
    }
  } else {
    if (acc.x < 0) {
      return DIRECTION_BOTTOM_EDGE;
    } else {
      return DIRECTION_TOP_EDGE;
    }
  }
}

bool BMA423::getAccel(Accel &acc) {
  memset(&acc, 0, sizeof(acc));
  if (bma4_read_accel_xyz(&acc, &__devFptr) != BMA4_OK) {
    return false;
  }
  return true;
}

bool BMA423::getAccelEnable() {
  uint8_t en;
  bma4_get_accel_enable(&en, &__devFptr);
  return (en & BMA4_ACCEL_ENABLE_POS) == BMA4_ACCEL_ENABLE_POS;
}

bool BMA423::disableAccel() { return enableAccel(false); }

bool BMA423::enableAccel(bool en) {
  return (BMA4_OK ==
          bma4_set_accel_enable(en ? BMA4_ENABLE : BMA4_DISABLE, &__devFptr));
}

bool BMA423::setAccelConfig(Acfg &cfg) {
  return (BMA4_OK == bma4_set_accel_config(&cfg, &__devFptr));
}

bool BMA423::getAccelConfig(Acfg &cfg) {
  return (BMA4_OK == bma4_get_accel_config(&cfg, &__devFptr));
}

bool BMA423::setRemapAxes(struct bma423_axes_remap *remap_data) {
  return (BMA4_OK == bma423_set_remap_axes(remap_data, &__devFptr));
}

bool BMA423::applyWatchConfiguration() {
  // Accel config. ACC_CONF.acc_perf_mode is a 1-bit field (0=CIC_AVG, 1=
  // CONTINUOUS); BMA4_LOW_POWER_MODE (=2) is NOT a valid register value, and the
  // driver's validate_bandwidth_perfmode() rejects it, so setAccelConfig() used
  // to fail silently and the ODR/bandwidth/perf_mode were never written. Per the
  // datasheet, low power = adv_power_save=1 (set by wakeUp() below) +
  // acc_perf_mode=0 (CIC_AVG). ODR 50 Hz: the BMA423 TILT stabilization is
  // ODR-independent (measured: 100 vs 200 Hz identical raise-to-wake), so pick
  // the ODR for power — 50 Hz per the power audit; step counter needs ODR >= 25 Hz.
  Acfg cfg = {
      .odr       = BMA4_OUTPUT_DATA_RATE_50HZ,
      .bandwidth = BMA4_ACCEL_OSR4_AVG1,
      .perf_mode = BMA4_CIC_AVG_MODE,
      .range     = BMA4_ACCEL_RANGE_2G,
  };
  if (!setAccelConfig(cfg)) {
    ESP_LOGE("BMA423", "setAccelConfig FAILED (ODR=0x%02X)", (unsigned)cfg.odr);
  } else {
    ESP_LOGI("BMA423", "Accel config written: ODR=0x%02X bw=0x%X perf=0x%X",
             (unsigned)cfg.odr, (unsigned)cfg.bandwidth, (unsigned)cfg.perf_mode);
  }
  wakeUp();
  enableAccel();

  struct bma4_int_pin_config config = {
      .edge_ctrl = BMA4_EDGE_TRIGGER,
      .lvl       = BMA4_ACTIVE_HIGH,
      .od        = BMA4_PUSH_PULL,
      .output_en = BMA4_OUTPUT_ENABLE,
      .input_en  = BMA4_INPUT_DISABLE,
  };
  setINTPinConfig(config, BMA4_INTR1_MAP);

  struct bma423_axes_remap remap_data = {
      .x_axis      = 1,
      .x_axis_sign = 0,
      .y_axis      = 0,
      .y_axis_sign = 0,
      .z_axis      = 2,
      .z_axis_sign = 1,
  };
  setRemapAxes(&remap_data);
  enableFeature(BMA423_STEP_CNTR, true);

  enableFeature(BMA423_WAKEUP, true);
  enableWakeupInterrupt();

  enableFeature(BMA423_TILT, true);
  enableTiltInterrupt();
  return true;
}

bool BMA423::resetStepCounter() {
  // Fast path: Bosch RST bit in the step-counter feature config. Per the
  // datasheet the reset_counter flag is "only interpreted if the step counter
  // is enabled" and is "automatically reset" once the DSP consumes it. We check
  // the EN bit before writing RST so a bad feature-config read can never corrupt
  // the configuration; any surprise falls back to the reliable full reset.
  uint8_t featureCfg[BMA423_FEATURE_SIZE] = {0};
  const uint8_t rstByteIdx = BMA423_STEP_CNTR_OFFSET + 1; // 0x37
  bool fastPathDone = false;

  uint16_t readRslt =
      bma4_read_regs(BMA4_FEATURE_CONFIG_ADDR, featureCfg, BMA423_FEATURE_SIZE, &__devFptr);
  if (readRslt != BMA4_OK) {
    ESP_LOGW("BMA423", "Step reset: feature read failed 0x%04X, full reset", readRslt);
  } else if (!(featureCfg[rstByteIdx] & BMA423_STEP_CNTR_EN_MSK)) {
    ESP_LOGW("BMA423", "Step reset: counter not enabled (0x%02X @0x37), full reset",
             featureCfg[rstByteIdx]);
  } else {
    featureCfg[rstByteIdx] |= BMA423_STEP_CNTR_RST_MSK; // set RST, keep EN
    uint16_t writeRslt =
        bma4_write_regs(BMA4_FEATURE_CONFIG_ADDR, featureCfg, BMA423_FEATURE_SIZE, &__devFptr);
    if (writeRslt != BMA4_OK) {
      ESP_LOGW("BMA423", "Step reset: feature write failed 0x%04X, full reset", writeRslt);
    } else {
      // The DSP consumes the RST flag while awake; keep APS off and poll the
      // counter (15 x 10 ms) until it reads 0.
      shutDown();
      uint32_t count = 0;
      for (int i = 0; i < 15; i++) {
        __delayCallBlackFptr(10);
        if (bma423_step_counter_output(&count, &__devFptr) == BMA4_OK && count == 0) {
          fastPathDone = true;
          break;
        }
      }
      wakeUp();
      if (!fastPathDone) {
        ESP_LOGW("BMA423", "Step reset: RST not consumed (count=%lu), full reset",
                 (unsigned long)count);
      }
    }
  }

  if (fastPathDone) {
    return true;
  }

  // Fast path did not complete: fall back to the reliable full reset.
  return hardReset();
}

bool BMA423::hardReset() {
  // Soft-reset the chip (all registers back to 0, counter included), then
  // re-init and re-apply the watch configuration. Used by the manual "Reset
  // steps" option to also rebuild a sensor whose configuration was lost, and
  // as the resetStepCounter() fallback. The counter lives in the sensor, which
  // keeps its power across an ESP32 reset, so zeroing it here survives a chip
  // reset / reflash.
  softReset();
  __delayCallBlackFptr(20);

  if (bma423_init(&__devFptr) != BMA4_OK) {
    ESP_LOGE("BMA423", "hard reset init failed");
    return false;
  }
  if (bma423_write_config_file(&__devFptr) != BMA4_OK) {
    ESP_LOGE("BMA423", "hard reset config write failed");
    return false;
  }
  return applyWatchConfiguration();
}

bool BMA423::getCounter(uint32_t &out) {
  uint32_t stepCount = 0;
  if (bma423_step_counter_output(&stepCount, &__devFptr) == BMA4_OK) {
    out = stepCount;
    return true;
  }
  return false;
}

bool BMA423::setINTPinConfig(struct bma4_int_pin_config config,
                             uint8_t pinMap) {
  return BMA4_OK == bma4_set_int_pin_config(&config, pinMap, &__devFptr);
}

bool BMA423::getINT() {
  return bma423_read_int_status(&__IRQ_MASK, &__devFptr) == BMA4_OK;
}

uint8_t BMA423::getIRQMASK() { return __IRQ_MASK; }

bool BMA423::disableIRQ(uint16_t int_map) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP, int_map, BMA4_DISABLE,
                                          &__devFptr));
}

bool BMA423::enableIRQ(uint16_t int_map) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP, int_map, BMA4_ENABLE,
                                          &__devFptr));
}

bool BMA423::enableFeature(uint8_t feature, uint8_t enable) {
  if ((feature & BMA423_STEP_CNTR) == BMA423_STEP_CNTR) {
    bma423_step_detector_enable(enable ? BMA4_ENABLE : BMA4_DISABLE,
                                &__devFptr);
  }
  return (BMA4_OK == bma423_feature_enable(feature, enable, &__devFptr));
}

bool BMA423::isStepCounter() {
  return (bool)(BMA423_STEP_CNTR_INT & __IRQ_MASK);
}

bool BMA423::isDoubleClick() { return (bool)(BMA423_WAKEUP_INT & __IRQ_MASK); }

bool BMA423::isTilt() { return (bool)(BMA423_TILT_INT & __IRQ_MASK); }

bool BMA423::isActivity() { return (bool)(BMA423_ACTIVITY_INT & __IRQ_MASK); }

bool BMA423::isAnyNoMotion() {
  return (bool)(BMA423_ANY_NO_MOTION_INT & __IRQ_MASK);
}

bool BMA423::enableStepCountInterrupt(bool en) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP, BMA423_STEP_CNTR_INT,
                                          en, &__devFptr));
}

bool BMA423::enableTiltInterrupt(bool en) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP, BMA423_TILT_INT, en,
                                          &__devFptr));
}

bool BMA423::enableWakeupInterrupt(bool en) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP, BMA423_WAKEUP_INT, en,
                                          &__devFptr));
}

bool BMA423::enableAnyNoMotionInterrupt(bool en) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP,
                                          BMA423_ANY_NO_MOTION_INT, en,
                                          &__devFptr));
}

bool BMA423::enableActivityInterrupt(bool en) {
  return (BMA4_OK == bma423_map_interrupt(BMA4_INTR1_MAP, BMA423_ACTIVITY_INT,
                                          en, &__devFptr));
}

const char *BMA423::getActivity() {
  uint8_t activity;
  bma423_activity_output(&activity, &__devFptr);
  if (activity & BMA423_USER_STATIONARY) {
    return "BMA423_USER_STATIONARY";
  } else if (activity & BMA423_USER_WALKING) {
    return "BMA423_USER_WALKING";
  } else if (activity & BMA423_USER_RUNNING) {
    return "BMA423_USER_RUNNING";
  } else if (activity & BMA423_STATE_INVALID) {
    return "BMA423_STATE_INVALID";
  }
  return "None";
}
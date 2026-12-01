// Helpers for bench.yaml: pin readback, raw INA226 register reads and the
// PASS/FAIL tally for the cycle report.
#pragma once
#include "esphome.h"
#include "driver/gpio.h"

namespace bench {

static const char *const TAG = "bench";

struct Tally {
  int pass = 0, fail = 0, warn = 0;
  void reset() { pass = fail = warn = 0; }
};
inline Tally &tally() {
  static Tally t;
  return t;
}

inline void pass(const char *item, const std::string &detail) {
  tally().pass++;
  ESP_LOGI(TAG, "[PASS] %-12s %s", item, detail.c_str());
}
inline void fail(const char *item, const std::string &detail) {
  tally().fail++;
  ESP_LOGE(TAG, "[FAIL] %-12s %s", item, detail.c_str());
}
inline void warn(const char *item, const std::string &detail) {
  tally().warn++;
  ESP_LOGW(TAG, "[WARN] %-12s %s", item, detail.c_str());
}
inline void info(const char *item, const std::string &detail) {
  ESP_LOGI(TAG, "[INFO] %-12s %s", item, detail.c_str());
}

// Keep the output driver and add the input path, so the pad level can be read
// back while the pin is driven. A pad that does not follow its driver is
// shorted (solder bridge, wrong part, damaged pin).
inline void enable_readback(int gpio) { gpio_input_enable((gpio_num_t) gpio); }
inline int level(int gpio) { return gpio_get_level((gpio_num_t) gpio); }

// Read a 16-bit big-endian INA226 register. Returns -1 when the device does
// not acknowledge.
inline int ina_reg(i2c::I2CBus *bus, uint8_t addr, uint8_t reg) {
  uint8_t buf[2] = {0, 0};
  if (bus->write_readv(addr, &reg, 1, buf, 2) != i2c::ERROR_OK)
    return -1;
  return (buf[0] << 8) | buf[1];
}

inline bool i2c_ack(i2c::I2CBus *bus, uint8_t addr) {
  return bus->write_readv(addr, nullptr, 0, nullptr, 0) == i2c::ERROR_OK;
}

// Drive the pin high, read the pad, drive it low, read the pad, then leave it
// in end_state. Logs PASS when the pad follows the driver both ways.
inline void check_drive(const char *name, output::BinaryOutput *out, int gpio, bool end_state);

// Test an external pull-up against the chip's internal pull-down (~45 kOhm):
// with a 4.7 kOhm pull-up fitted the pad sits near 3.0 V and reads 1; with it
// missing the pad reads 0. The pin is left as an output driven high, which is
// how ESPHome's 1-Wire driver leaves the bus between transactions.
inline int pullup_test(int gpio) {
  gpio_num_t g = (gpio_num_t) gpio;
  gpio_set_direction(g, GPIO_MODE_INPUT);
  gpio_set_pull_mode(g, GPIO_PULLDOWN_ONLY);
  delayMicroseconds(500);
  int v = gpio_get_level(g);
  gpio_set_pull_mode(g, GPIO_FLOATING);
  gpio_set_level(g, 1);
  gpio_set_direction(g, GPIO_MODE_OUTPUT);
  return v;
}

inline std::string fmt(const char *f, ...) {
  char buf[160];
  va_list ap;
  va_start(ap, f);
  vsnprintf(buf, sizeof(buf), f, ap);
  va_end(ap);
  return buf;
}

}  // namespace bench

namespace bench {
inline void check_drive(const char *name, output::BinaryOutput *out, int gpio, bool end_state) {
  out->turn_on();
  delayMicroseconds(50);
  int hi = level(gpio);
  out->turn_off();
  delayMicroseconds(50);
  int lo = level(gpio);
  if (end_state)
    out->turn_on();
  std::string d = fmt("GPIO%d driven 1 reads %d, driven 0 reads %d", gpio, hi, lo);
  if (hi == 1 && lo == 0)
    pass(name, d);
  else if (hi == 0)
    fail(name, d + "  -> pad held low: short to GND or a bridge");
  else
    fail(name, d + "  -> pad held high: short to 3V3/5V or a bridge");
}
}  // namespace bench

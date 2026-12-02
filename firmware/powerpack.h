// Product firmware logic for the 12 V powerpack: power state, hold-up timer,
// soft cutoff, 12 V output control, the fault and caution codes, and the LED
// patterns. Plain C++ with no ESPHome dependency, so it builds and is tested on
// the host (firmware/test/test_powerpack.cpp). powerpack.yaml feeds it sensor
// readings once a second and copies its decisions to the pins.
//
// The codes and patterns are defined in led_status.md; keep the two in step.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace pp {

// ------------------------------------------------------------- thresholds
// led_status.md, "Thresholds". Values marked [TBC] there are bench items.
struct Config {
  // Ignition (architecture.md, "Sensing"): VCAR above ign_v is on. Off needs
  // ign_off_ms below it, so a crank dip does not start the hold-up.
  float ign_v = 9.0f;
  uint32_t ign_off_ms = 5000;

  // Soft cutoff on the battery (architecture.md, "Power control"): the battery
  // voltage, filtered, below the step for the battery temperature for cut_ms.
  // No probe reading = the coldest step.
  float cut_warm = 11.65f;   // above 0 C (owner, 2026-12-01: was 11.9)
  float cut_cold = 12.2f;    // 0 to -20 C
  float cut_frozen = 12.4f;  // below -20 C, or no probe
  uint32_t cut_ms = 5000;   // rides through load spikes (owner, 2026-12-01: was 10 s)
  float min_valid_batt = 5.0f;  // below this there is no battery reading (XIAO on USB)
  uint32_t shutdown_ms = 5000;  // G4 shown this long, then HOLD is released

  // Y2 battery low
  float low_margin = 0.3f;   // on the battery: within this of the cutoff
  float low_on_car = 12.0f;  // on the car feed: battery below this for 60 s

  // Y4 car feed marginal
  float feed_low = 12.7f;     // ignition on, VCAR below this for 5 min
  float feed_high = 15.0f;    // ignition on, feed above this for 10 s

  // R0 critical
  float batt_dead = 10.0f;    // ignition on, battery below this for 10 s
  float batt_crit_c = 60.0f;  // battery temperature
  float feed_crit = 15.5f;    // ignition on, feed above this for 10 s: 12 V output off too

  // R1 not charging
  float open_diff = 0.5f;      // feed - battery above this ...
  float open_a = 0.02f;        // ... with the charge current below this for 60 s
  float nobatt_a = 0.010f;     // |battery current| below this for 30 min with the feed above 13 V
  float nobatt_feed = 13.0f;

  // R2 temperature
  float batt_hot_c = 50.0f;
  float chip_hot_c = 85.0f;

  // R3 12 V output: firmware switch-off on overload (the 12 V output current
  // plus the 5 V rail's input, as U_MON_OUT measures it)
  float overload_avg_a = 4.5f;  // 60 s average
  float overload_peak_a = 7.0f; // for 5 s
};

// ------------------------------------------------------------------- codes
// G: power state, shown on green. One at a time.
enum class Power : uint8_t { BOOT, DRIVING, HOLDUP, HOLDUP_NO_TIMER, SHUTTING_DOWN, OFF };

// Y: cautions, shown on yellow. Several can be active; the lowest number shows.
enum Caution : uint8_t { Y1_SHUTDOWN_SOON = 1, Y2_BATTERY_LOW, Y3_TIMER_LOW, Y4_FEED_MARGINAL, Y5_NO_NETWORK };
// R: faults, shown on red. R0 is solid red; R1-R4 flash that many times.
enum Fault : uint8_t { R0_CRITICAL = 0, R1_NOT_CHARGING, R2_TEMPERATURE, R3_OUTPUT_OFF, R4_INTERNAL };

enum class Shutdown : uint8_t { NONE, TIMER, LOW_BATTERY };

inline bool ok(float x) { return !std::isnan(x); }

// True once `cond` has held for on_ms; false again once it has been false for
// off_ms.
class Debounce {
 public:
  bool update(bool cond, uint32_t now, uint32_t on_ms, uint32_t off_ms = 5000) {
    if (cond != pending_) {
      pending_ = cond;
      since_ = now;
    }
    uint32_t held = now - since_;
    if (cond && !state_ && held >= on_ms) state_ = true;
    if (!cond && state_ && held >= off_ms) state_ = false;
    return state_;
  }
  bool state() const { return state_; }

 private:
  bool state_ = false, pending_ = false;
  uint32_t since_ = 0;
};

// One second's readings. NaN = no reading.
struct Inputs {
  uint32_t now_ms = 0;
  float vcar = NAN;    // VCAR_SENSE, V (ADC)
  float vbat = NAN;    // VBAT_SENSE, V (ADC)
  float sys_v = NAN;   // SYS, V (U_MON_IN bus voltage)
  float in_a = NAN;    // car feed in, A (U_MON_IN)
  float out_a = NAN;   // out to the 12 V output and the 5 V rail, A (U_MON_OUT)
  float out_w = NAN;   // W (U_MON_OUT)
  float t_batt = NAN;  // DS18B20, C
  float t_chip = NAN;  // ESP32, C
  bool ina_in_ok = true, ina_out_ok = true;
  bool network_ok = true;  // Wi-Fi and MQTT connected
  float holdup_min = 30;   // setting; 0 = no timer
  bool user_out_on = true; // the "12 V output" switch in Home Assistant
};

struct ShutdownReport {
  Shutdown reason = Shutdown::NONE;
  float batt_v = NAN, t_batt = NAN, wh = 0, minutes = 0;
};

class Controller {
 public:
  Config cfg;

  void update(const Inputs &in) {
    uint32_t now = in.now_ms;
    float dt = have_last_ ? (now - last_now_) / 1000.0f : 0.0f;
    have_last_ = true;
    last_now_ = now;
    in_ = in;
    if (ok(in.t_batt)) t_last_ = in.t_batt;

    // Battery current, + = charging (architecture.md, "Current monitors").
    batt_a_ = (ok(in.in_a) && ok(in.out_a)) ? in.in_a - in.out_a : NAN;
    // Battery voltage: SYS from U_MON_IN when it is valid (on the battery SYS
    // is the battery less U_OR2's drop, and the hardware cutoff watches SYS),
    // else the VBAT_SENSE ADC.
    float bv = (ok(in.sys_v) && in.sys_v >= cfg.min_valid_batt) ? in.sys_v : in.vbat;
    // The filter restarts at the reading when it comes up from "no battery"
    // (a battery plugged in with the XIAO on USB), so it does not ramp up
    // from 0 V through the soft cutoff.
    if (ok(bv)) {
      bool was_valid = ok(batt_f_) && batt_f_ >= cfg.min_valid_batt;
      batt_f_ = was_valid ? batt_f_ + 0.3f * (bv - batt_f_) : bv;
    }

    update_ignition(in, now);
    if (!ign_known_) return;  // no VCAR reading yet: stay in BOOT

    if (!ign_ && ok(in.out_w)) wh_ += in.out_w * dt / 3600.0f;

    update_power(in, now);
    update_output(in, now, dt);
    update_codes(in, now);
  }

  // ---- decisions for the pins
  bool hold() const { return power_ != Power::OFF; }
  bool out_enabled() const { return in_.user_out_on && !ov_off_ && !ol_off_; }

  // ---- state for the LEDs and Home Assistant
  Power power() const { return power_; }
  bool ignition() const { return ign_; }
  uint32_t cautions() const { return cautions_; }  // bit n = Yn
  uint32_t faults() const { return faults_; }      // bit n = Rn
  int caution() const {  // highest-priority caution, 0 = none
    for (int n = 1; n <= 5; n++)
      if (cautions_ & (1u << n)) return n;
    return 0;
  }
  int fault() const {  // highest-priority fault, -1 = none
    for (int n = 0; n <= 4; n++)
      if (faults_ & (1u << n)) return n;
    return -1;
  }
  float cutoff_v() const {
    // Last good probe reading, unless the probe has been declared missing.
    float t = ok(in_.t_batt) ? in_.t_batt : (probe_ ? NAN : t_last_);
    if (!ok(t)) return cfg.cut_frozen;
    if (t > 0) return cfg.cut_warm;
    if (t >= -20) return cfg.cut_cold;
    return cfg.cut_frozen;
  }
  // False in the first seconds after a start, before the probe has been read
  // or declared missing: the soft cutoff waits rather than use the coldest
  // step by default (the hardware cutoff covers that window).
  bool cutoff_ready() const { return ok(in_.t_batt) || ok(t_last_) || probe_; }
  bool timer_running() const { return power_ == Power::HOLDUP; }
  // Seconds left on the hold-up timer; -1 when no timer is running.
  int32_t remaining_s() const {
    if (power_ != Power::HOLDUP) return -1;
    int32_t total = (int32_t) (in_.holdup_min * 60.0f);
    int32_t gone = (int32_t) ((last_now_ - ign_off_at_) / 1000);
    return total > gone ? total - gone : 0;
  }
  float battery_v() const { return batt_f_; }
  float battery_a() const { return batt_a_; }
  float wh_on_battery() const { return wh_; }

  // True once per shutdown, when it starts: publish the report then.
  bool take_shutdown_edge() {
    bool e = shutdown_edge_;
    shutdown_edge_ = false;
    return e;
  }
  const ShutdownReport &report() const { return report_; }

  // ---- text for Home Assistant and the log
  std::string power_text() const {
    switch (power_) {
      case Power::BOOT: return "G0 starting";
      case Power::DRIVING: return "G1 on the car feed";
      case Power::HOLDUP: return "G2 on the battery, hold-up timer running";
      case Power::HOLDUP_NO_TIMER: return "G3 on the battery, no timer (runs to the cutoff)";
      case Power::SHUTTING_DOWN:
        return report_.reason == Shutdown::LOW_BATTERY ? "G4 shutting down: battery low" : "G4 shutting down: timer";
      case Power::OFF: return "G5 off";
    }
    return "?";
  }
  std::string codes_text() const {
    std::string s = power_text();
    for (int n = 0; n <= 4; n++)
      if (faults_ & (1u << n)) s += " | " + fault_text(n);
    for (int n = 1; n <= 5; n++)
      if (cautions_ & (1u << n)) s += " | " + caution_text(n);
    return s;
  }
  // What the LEDs show, e.g. "G2 Y3 R3".
  std::string led_text() const {
    std::string s = power_text().substr(0, 2);
    if (caution()) s += " Y" + std::to_string(caution());
    if (fault() >= 0) s += " R" + std::to_string(fault());
    return s;
  }
  std::string fault_text(int n) const {
    switch (n) {
      case R0_CRITICAL: {
        std::string d;
        if (crit_dead_) d += ", battery below " + fmt1(cfg.batt_dead) + " V on the car feed";
        if (crit_hot_) d += ", battery above " + fmt1(cfg.batt_crit_c) + " C";
        if (crit_ov_) d += ", car feed above " + fmt1(cfg.feed_crit) + " V";
        return "R0 critical" + d;
      }
      case R1_NOT_CHARGING:
        return open_ ? "R1 not charging: charge path open (F_CHG, R_CHG)"
                     : "R1 not charging: no battery current (battery or F_BAT missing?)";
      case R2_TEMPERATURE: {
        std::string d;
        if (probe_) d += ", battery probe missing";
        if (batt_hot_) d += ", battery above " + fmt1(cfg.batt_hot_c) + " C";
        if (chip_hot_) d += ", ESP32 above " + fmt1(cfg.chip_hot_c) + " C";
        return "R2 temperature" + d;
      }
      case R3_OUTPUT_OFF:
        if (ov_off_) return "R3 12 V output off: car feed overvoltage";
        if (ol_off_) return "R3 12 V output off: overload (switch it on again to reset)";
        return "R3 12 V output off: switched off from Home Assistant";
      case R4_INTERNAL: {
        std::string d;
        if (!in_.ina_in_ok) d += ", U_MON_IN not answering";
        if (!in_.ina_out_ok) d += ", U_MON_OUT not answering";
        if (!ok(in_.vcar) || !ok(in_.vbat)) d += ", ADC reading missing";
        if (mismatch_) d += ", SYS and VBAT_SENSE disagree";
        return "R4 internal fault" + d;
      }
    }
    return "?";
  }
  std::string caution_text(int n) const {
    switch (n) {
      case Y1_SHUTDOWN_SOON: return "Y1 shutdown in under a minute";
      case Y2_BATTERY_LOW:
        return ign_ ? "Y2 battery low (recharging)" : "Y2 battery low: near the " + fmt2(cutoff_v()) + " V cutoff";
      case Y3_TIMER_LOW: return "Y3 hold-up timer under 5 min";
      case Y4_FEED_MARGINAL: return feed_hi_ ? "Y4 car feed high" : "Y4 car feed low: the battery is carrying the load";
      case Y5_NO_NETWORK: return "Y5 no network (Wi-Fi or MQTT)";
    }
    return "?";
  }

 private:
  static std::string fmt2(float v) {
    char b[16];
    snprintf(b, sizeof b, "%.2f", v);
    return b;
  }
  static std::string fmt1(float v) {
    char b[16];
    snprintf(b, sizeof b, "%.1f", v);
    return b;
  }

  void update_ignition(const Inputs &in, uint32_t now) {
    if (!ok(in.vcar)) return;
    bool car = in.vcar > cfg.ign_v;
    if (!ign_known_) {
      ign_known_ = true;
      ign_ = car;
      if (car) on_ignition_on(now);
      else on_ignition_off(now);
      return;
    }
    if (car) {
      below_ = false;
      if (!ign_) {
        ign_ = true;
        on_ignition_on(now);
      }
    } else {
      if (!below_) {
        below_ = true;
        below_since_ = now;
      }
      if (ign_ && now - below_since_ >= cfg.ign_off_ms) {
        ign_ = false;
        on_ignition_off(now);
      }
    }
  }
  void on_ignition_on(uint32_t) {
    power_ = Power::DRIVING;
    ol_off_ = false;  // a new drive clears an overload switch-off
  }
  void on_ignition_off(uint32_t now) {
    ign_off_at_ = now;
    wh_ = 0;
    power_ = Power::HOLDUP;
  }

  void update_power(const Inputs &in, uint32_t now) {
    if (ign_) {
      power_ = Power::DRIVING;
      return;
    }
    if (power_ == Power::OFF) return;
    if (power_ == Power::SHUTTING_DOWN) {
      if (now - shut_at_ >= cfg.shutdown_ms) power_ = Power::OFF;
      return;
    }
    bool timer = in.holdup_min >= 1.0f;
    power_ = timer ? Power::HOLDUP : Power::HOLDUP_NO_TIMER;
    bool low = cutoff_ready() && ok(batt_f_) && batt_f_ >= cfg.min_valid_batt && batt_f_ < cutoff_v();
    if (cut_db_.update(low, now, cfg.cut_ms, 0)) start_shutdown(Shutdown::LOW_BATTERY, now);
    else if (timer && remaining_s() == 0) start_shutdown(Shutdown::TIMER, now);
  }
  void start_shutdown(Shutdown why, uint32_t now) {
    power_ = Power::SHUTTING_DOWN;
    shut_at_ = now;
    shutdown_edge_ = true;
    report_.reason = why;
    report_.batt_v = batt_f_;
    report_.t_batt = in_.t_batt;
    report_.wh = wh_;
    report_.minutes = (now - ign_off_at_) / 60000.0f;
  }

  float feed_high_reading(const Inputs &in) const {
    // With the ignition on SYS follows the higher of the feed and the battery,
    // and U_MON_IN reads it precisely; the ADC reading covers a failed U_MON_IN.
    if (ok(in.sys_v) && ok(in.vcar)) return std::fmax(in.sys_v, in.vcar);
    return ok(in.sys_v) ? in.sys_v : in.vcar;
  }

  void update_output(const Inputs &in, uint32_t now, float dt) {
    if (in.user_out_on && !last_user_on_) ol_off_ = false;  // switched on again: reset
    last_user_on_ = in.user_out_on;

    float feed = feed_high_reading(in);
    // Overvoltage: off above feed_crit, back on once below feed_high for 30 s.
    bool ov = ign_ && ok(feed) && feed > (ov_off_ ? cfg.feed_high : cfg.feed_crit);
    ov_off_ = ov_db_.update(ov, now, 10000, 30000);

    if (ok(in.out_a)) {
      float k = dt > 0 ? std::fmin(dt / 60.0f, 1.0f) : 1.0f;
      out_avg_ = ok(out_avg_) ? out_avg_ + k * (in.out_a - out_avg_) : in.out_a;
    }
    bool peak = peak_db_.update(ok(in.out_a) && in.out_a > cfg.overload_peak_a, now, 5000, 0);
    if (in.user_out_on && !ol_off_ && ((ok(out_avg_) && out_avg_ > cfg.overload_avg_a) || peak)) {
      ol_off_ = true;
      out_avg_ = NAN;
    }
  }

  void update_codes(const Inputs &in, uint32_t now) {
    float feed = feed_high_reading(in);
    faults_ = cautions_ = 0;

    // R0 critical
    crit_dead_ = dead_db_.update(ign_ && ok(in.vbat) && in.vbat < cfg.batt_dead, now, 10000);
    crit_hot_ = hot_db_.update(ok(in.t_batt) && in.t_batt > cfg.batt_crit_c, now, 5000);
    crit_ov_ = ov_off_;
    if (crit_dead_ || crit_hot_ || crit_ov_) faults_ |= 1u << R0_CRITICAL;

    // R1 not charging
    open_ = open_db_.update(ign_ && ok(feed) && ok(in.vbat) && ok(batt_a_) && feed - in.vbat > cfg.open_diff &&
                                batt_a_ < cfg.open_a,
                            now, 60000, 10000);
    nobatt_ = nobatt_db_.update(ign_ && ok(feed) && feed > cfg.nobatt_feed && ok(batt_a_) &&
                                    std::fabs(batt_a_) < cfg.nobatt_a,
                                now, 30 * 60000, 10000);
    if (open_ || nobatt_) faults_ |= 1u << R1_NOT_CHARGING;

    // R2 temperature
    probe_ = probe_db_.update(!ok(in.t_batt), now, 30000, 0);
    batt_hot_ = bhot_db_.update(ok(in.t_batt) && in.t_batt > cfg.batt_hot_c, now, 5000);
    chip_hot_ = chip_db_.update(ok(in.t_chip) && in.t_chip > cfg.chip_hot_c, now, 5000);
    if (probe_ || batt_hot_ || chip_hot_) faults_ |= 1u << R2_TEMPERATURE;

    // R3 12 V output off
    if (!out_enabled()) faults_ |= 1u << R3_OUTPUT_OFF;

    // R4 internal
    mismatch_ = mism_db_.update(!ign_ && ok(in.sys_v) && ok(in.vbat) && in.sys_v > cfg.min_valid_batt &&
                                    std::fabs(in.sys_v - in.vbat) > 1.0f,
                                now, 60000);
    bool internal = !in.ina_in_ok || !in.ina_out_ok || !ok(in.vcar) || !ok(in.vbat) || mismatch_;
    if (int_db_.update(internal, now, 10000)) faults_ |= 1u << R4_INTERNAL;

    // Y1, Y3 timer
    int32_t rem = remaining_s();
    if (rem >= 0 && rem < 60) cautions_ |= 1u << Y1_SHUTDOWN_SOON;
    if (rem >= 0 && rem < 300) cautions_ |= 1u << Y3_TIMER_LOW;

    // Y2 battery low
    bool low_car = lowcar_db_.update(ign_ && ok(in.vbat) && in.vbat < cfg.low_on_car, now, 60000);
    bool low_bat = lowbat_db_.update(!ign_ && cutoff_ready() && ok(batt_f_) && batt_f_ >= cfg.min_valid_batt &&
                                         batt_f_ < cutoff_v() + cfg.low_margin,
                                     now, 5000);
    if (ign_ ? low_car : low_bat) cautions_ |= 1u << Y2_BATTERY_LOW;

    // Y4 car feed
    bool flow = flow_db_.update(ign_ && ok(in.vcar) && in.vcar < cfg.feed_low, now, 5 * 60000, 30000);
    feed_hi_ = fhigh_db_.update(ign_ && ok(feed) && feed > cfg.feed_high, now, 10000);
    if (flow || feed_hi_) cautions_ |= 1u << Y4_FEED_MARGINAL;

    // Y5 network
    if (net_db_.update(!in.network_ok, now, 60000, 0)) cautions_ |= 1u << Y5_NO_NETWORK;
  }

  Inputs in_;
  bool have_last_ = false;
  uint32_t last_now_ = 0;

  bool ign_known_ = false, ign_ = false, below_ = false;
  uint32_t below_since_ = 0, ign_off_at_ = 0, shut_at_ = 0;
  Power power_ = Power::BOOT;
  bool shutdown_edge_ = false;
  ShutdownReport report_;
  float batt_f_ = NAN, batt_a_ = NAN, wh_ = 0, out_avg_ = NAN, t_last_ = NAN;

  bool last_user_on_ = true, ov_off_ = false, ol_off_ = false;
  uint32_t faults_ = 0, cautions_ = 0;
  bool crit_dead_ = false, crit_hot_ = false, crit_ov_ = false, open_ = false, nobatt_ = false, probe_ = false,
       batt_hot_ = false, chip_hot_ = false, mismatch_ = false, feed_hi_ = false;

  Debounce cut_db_, ov_db_, peak_db_, dead_db_, hot_db_, open_db_, nobatt_db_, probe_db_, bhot_db_, chip_db_,
      mism_db_, int_db_, lowcar_db_, lowbat_db_, flow_db_, fhigh_db_, net_db_;
};

// -------------------------------------------------------------------- LEDs
// led_status.md, "Patterns". Called every 50 ms.
struct LedOut {
  bool green = false, yellow = false;
  float red = 0;  // PWM level
};

class LedPlayer {
 public:
  static constexpr uint32_t LAMP_TEST_MS = 1000;
  static constexpr float RED_DIM = 0.25f;  // red is much brighter than green at the same current

  LedOut render(const Controller &c, uint32_t now) {
    LedOut o;
    if (!started_) {
      started_ = true;
      t_start_ = now;
    }
    if (now - t_start_ < LAMP_TEST_MS) {  // lamp test at every start
      o.green = o.yellow = true;
      o.red = RED_DIM;
      return o;
    }
    Power p = c.power();
    if (p == Power::OFF) return o;
    if (p == Power::SHUTTING_DOWN) {  // red and green alternate at 2 Hz
      o.green = (now % 500) < 250;
      o.red = o.green ? 0 : RED_DIM;
      return o;
    }
    switch (p) {
      case Power::DRIVING: o.green = (now % 3000) >= 100; break;  // on, 100 ms wink
      case Power::HOLDUP: o.green = (now % 2000) < 150; break;    // blip
      case Power::HOLDUP_NO_TIMER: o.green = double_blip(now % 2000); break;
      default: break;  // BOOT: dark
    }
    switch (c.caution()) {
      case Y1_SHUTDOWN_SOON: o.yellow = (now % 250) < 125; break;  // 4 Hz
      case Y2_BATTERY_LOW: o.yellow = true; break;
      case Y3_TIMER_LOW: o.yellow = (now % 1000) < 500; break;  // 1 Hz
      case Y4_FEED_MARGINAL: o.yellow = double_blip(now % 2000); break;
      case Y5_NO_NETWORK: o.yellow = (now % 3000) < 150; break;
      default: break;
    }
    int f = c.fault();
    if (f != red_code_) {  // restart the count so the first group is whole
      red_code_ = f;
      red_t0_ = now;
    }
    if (f == R0_CRITICAL) o.red = 1.0f;
    else if (f > 0) o.red = count_on(f, now - red_t0_) ? RED_DIM : 0;
    return o;
  }

  // N flashes of 200 ms on, 200 ms off, then 2 s dark.
  static bool count_on(int n, uint32_t t) {
    uint32_t period = n * 400 + 1800;
    t %= period;
    return t / 400 < (uint32_t) n && (t % 400) < 200;
  }
  static bool double_blip(uint32_t t) { return t < 150 || (t >= 300 && t < 450); }

 private:
  bool started_ = false;
  uint32_t t_start_ = 0;
  int red_code_ = -2;
  uint32_t red_t0_ = 0;
};

inline Controller &ctl() {
  static Controller c;
  return c;
}
inline LedPlayer &leds() {
  static LedPlayer l;
  return l;
}

}  // namespace pp

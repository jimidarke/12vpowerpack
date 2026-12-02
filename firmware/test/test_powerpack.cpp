// Host test for powerpack.h: the power states, timer, soft cutoff, output
// control, codes and LED patterns, one simulated second at a time.
//   g++ -std=c++17 -Wall -Wextra -I.. test_powerpack.cpp -o /tmp/t && /tmp/t
#include "powerpack.h"

#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
      failures++;                                                       \
    }                                                                   \
  } while (0)

using namespace pp;

// A healthy board on the car feed: 14.2 V feed, battery charging at 0.3 A.
static Inputs driving() {
  Inputs in;
  in.vcar = 14.2f;
  in.vbat = 13.4f;
  in.sys_v = 14.18f;
  in.in_a = 1.3f;
  in.out_a = 1.0f;
  in.out_w = 14.0f;
  in.t_batt = 20.0f;
  in.t_chip = 35.0f;
  return in;
}
// The same board parked: no feed, battery 12.7 V carrying 1 A.
static Inputs parked() {
  Inputs in = driving();
  in.vcar = 0.5f;
  in.vbat = 12.7f;
  in.sys_v = 12.68f;
  in.in_a = 0.0f;
  in.out_a = 1.0f;
  in.out_w = 12.7f;
  return in;
}

struct Sim {
  Controller c;
  uint32_t t = 0;
  void run(Inputs in, uint32_t seconds) {
    for (uint32_t i = 0; i < seconds; i++) {
      in.now_ms = t;
      c.update(in);
      t += 1000;
    }
  }
};

static void happy_path() {
  Sim s;
  s.run(driving(), 120);
  CHECK(s.c.power() == Power::DRIVING);
  CHECK(s.c.faults() == 0);
  CHECK(s.c.cautions() == 0);
  CHECK(s.c.hold());
  CHECK(s.c.out_enabled());
  CHECK(s.c.led_text() == "G1");
}

static void holdup_timer() {
  Sim s;
  s.run(driving(), 10);
  Inputs p = parked();
  p.holdup_min = 10;
  s.run(p, 4);  // inside the 5 s ignition-off delay
  CHECK(s.c.power() == Power::DRIVING);
  s.run(p, 2);
  CHECK(s.c.power() == Power::HOLDUP);
  CHECK(s.c.cautions() == 0);
  s.run(p, 5 * 60 + 1);  // just under 5 min left
  CHECK(s.c.caution() == Y3_TIMER_LOW);
  s.run(p, 4 * 60);  // 59 s left
  CHECK(s.c.caution() == Y1_SHUTDOWN_SOON);
  CHECK(s.c.hold());
  s.run(p, 59);  // expired
  CHECK(s.c.power() == Power::SHUTTING_DOWN);
  CHECK(s.c.take_shutdown_edge());
  CHECK(!s.c.take_shutdown_edge());
  CHECK(s.c.report().reason == Shutdown::TIMER);
  CHECK(s.c.report().wh > 1.5f);  // about 12.7 W for 10 min = 2.1 Wh
  CHECK(s.c.hold());
  s.run(p, 5);
  CHECK(s.c.power() == Power::OFF);
  CHECK(!s.c.hold());
  // Ignition back (only seen when the XIAO is on USB): drive again.
  s.run(driving(), 1);
  CHECK(s.c.power() == Power::DRIVING);
  CHECK(s.c.hold());
}

static void crank_dip_is_ignored() {
  Sim s;
  s.run(driving(), 10);
  Inputs dip = driving();
  dip.vcar = 8.0f;
  s.run(dip, 3);
  s.run(driving(), 1);
  CHECK(s.c.power() == Power::DRIVING);
}

static void no_timer() {
  Sim s;
  s.run(driving(), 10);
  Inputs p = parked();
  p.holdup_min = 0;
  s.run(p, 3 * 3600);
  CHECK(s.c.power() == Power::HOLDUP_NO_TIMER);
  CHECK(s.c.remaining_s() == -1);
  CHECK(s.c.caution() == 0);
}

static void soft_cutoff_by_temperature() {
  // 11.8 V on the battery: above the warm step (11.65 V), below the cold one (12.2 V).
  for (float t : {20.0f, -10.0f}) {
    Sim s;
    s.run(driving(), 10);
    Inputs p = parked();
    p.holdup_min = 0;
    p.t_batt = t;
    p.sys_v = p.vbat = 11.8f;
    s.run(p, 40);
    if (t > 0) {
      CHECK(s.c.power() == Power::HOLDUP_NO_TIMER);
      CHECK(s.c.caution() == Y2_BATTERY_LOW);  // within 0.3 V of 11.65 V
    } else {
      CHECK(s.c.power() == Power::SHUTTING_DOWN || s.c.power() == Power::OFF);
      CHECK(s.c.report().reason == Shutdown::LOW_BATTERY);
    }
  }
}

static void probe_late_at_start() {
  // Start on the battery at 11.9 V (above the warm step, below the no-probe
  // step): no shutdown while the probe's first reading is still to come.
  Sim s;
  Inputs p = parked();
  p.holdup_min = 0;
  p.sys_v = p.vbat = 11.9f;
  p.t_batt = NAN;
  s.run(p, 8);
  CHECK(s.c.power() == Power::HOLDUP_NO_TIMER);
  CHECK(s.c.caution() == 0);
  p.t_batt = 20.0f;
  s.run(p, 30);
  CHECK(s.c.power() == Power::HOLDUP_NO_TIMER);
  CHECK(s.c.caution() == Y2_BATTERY_LOW);
  // A probe that never answers: after 30 s the coldest step applies.
  Sim m;
  p.t_batt = NAN;
  m.run(p, 45);
  CHECK(m.c.power() == Power::SHUTTING_DOWN || m.c.power() == Power::OFF);
}

static void usb_only_bench() {
  // XIAO on USB-C, no feed, no battery: no shutdown on a 0 V "battery".
  Sim s;
  Inputs in;
  in.vcar = in.vbat = in.sys_v = 0.0f;
  in.in_a = in.out_a = in.out_w = 0.0f;
  in.t_batt = 22.0f;
  in.t_chip = 24.0f;
  in.holdup_min = 0;
  s.run(in, 120);
  CHECK(s.c.power() == Power::HOLDUP_NO_TIMER);
  CHECK(s.c.hold());
  CHECK(s.c.faults() == 0);
  // Battery plugged in (bench, 2026-12-01): no Y2 and no soft cutoff from the
  // filter ramping up from 0 V.
  in.sys_v = 13.25f;
  in.vbat = 13.21f;
  for (int i = 0; i < 15; i++) {
    s.run(in, 1);
    CHECK(s.c.caution() == 0);
  }
  CHECK(s.c.power() == Power::HOLDUP_NO_TIMER);
}

static void faults() {
  {  // R1: F_CHG open: battery well below the feed, no charge current.
    Sim s;
    Inputs in = driving();
    in.vbat = 12.6f;
    in.in_a = in.out_a = 1.0f;
    s.run(in, 59);
    CHECK(s.c.fault() == -1);
    s.run(in, 2);
    CHECK(s.c.fault() == R1_NOT_CHARGING);
    CHECK(s.c.led_text() == "G1 R1");
  }
  {  // R0 critical: shorted cell, battery at 9 V on the car feed.
    Sim s;
    Inputs in = driving();
    in.vbat = 9.0f;
    s.run(in, 11);
    CHECK(s.c.fault() == R0_CRITICAL);
  }
  {  // R0 overvoltage also switches the 12 V output off, and back on later.
    Sim s;
    s.run(driving(), 5);
    Inputs in = driving();
    in.vcar = 16.0f;
    in.sys_v = 15.98f;
    s.run(in, 11);
    CHECK(s.c.fault() == R0_CRITICAL);
    CHECK(!s.c.out_enabled());
    CHECK(s.c.faults() & (1u << R3_OUTPUT_OFF));
    in.vcar = 15.2f;  // between 15.0 and 15.5: stays off
    in.sys_v = 15.18f;
    s.run(in, 60);
    CHECK(!s.c.out_enabled());
    s.run(driving(), 31);
    CHECK(s.c.out_enabled());
  }
  {  // R2: probe missing.
    Sim s;
    Inputs in = driving();
    in.t_batt = NAN;
    s.run(in, 31);
    CHECK(s.c.fault() == R2_TEMPERATURE);
    CHECK(s.c.cutoff_v() == 12.4f);
  }
  {  // R3: switched off in Home Assistant.
    Sim s;
    Inputs in = driving();
    in.user_out_on = false;
    s.run(in, 2);
    CHECK(s.c.fault() == R3_OUTPUT_OFF);
    CHECK(!s.c.out_enabled());
  }
  {  // R3: overload latches until switched on again.
    Sim s;
    s.run(driving(), 5);
    Inputs in = driving();
    in.out_a = 8.0f;
    in.in_a = 8.3f;
    s.run(in, 6);
    CHECK(!s.c.out_enabled());
    s.run(driving(), 10);
    CHECK(!s.c.out_enabled());
    Inputs off = driving();
    off.user_out_on = false;
    s.run(off, 1);
    s.run(driving(), 1);
    CHECK(s.c.out_enabled());
  }
  {  // R4: a current monitor stops answering.
    Sim s;
    Inputs in = driving();
    in.ina_out_ok = false;
    s.run(in, 11);
    CHECK(s.c.fault() == R4_INTERNAL);
  }
}

static void cautions() {
  {  // Y4: engine off with the ignition on, feed 12.5 V for 5 min.
    Sim s;
    Inputs in = driving();
    in.vcar = 12.5f;
    in.sys_v = 12.7f;
    in.vbat = 12.72f;
    s.run(in, 5 * 60 + 1);
    CHECK(s.c.caution() == Y4_FEED_MARGINAL);
  }
  {  // Y5: no network for a minute.
    Sim s;
    Inputs in = driving();
    in.network_ok = false;
    s.run(in, 61);
    CHECK(s.c.caution() == Y5_NO_NETWORK);
  }
}

static void led_patterns() {
  CHECK(LedPlayer::count_on(3, 0));
  CHECK(!LedPlayer::count_on(3, 250));
  CHECK(LedPlayer::count_on(3, 850));
  CHECK(!LedPlayer::count_on(3, 1250));  // gap after three
  CHECK(LedPlayer::count_on(3, 3000));   // next group (period 3000)
  int flashes = 0;
  bool prev = false;
  for (uint32_t t = 0; t < 3000; t += 10) {
    bool on = LedPlayer::count_on(4, t);
    if (on && !prev) flashes++;
    prev = on;
  }
  CHECK(flashes == 4);

  Sim s;
  LedPlayer l;
  LedOut o = l.render(s.c, 100000);  // first call: lamp test
  CHECK(o.green && o.yellow && o.red > 0);
  s.run(driving(), 2);
  o = l.render(s.c, 102500);
  CHECK(o.green && !o.yellow && o.red == 0);
  o = l.render(s.c, 102050);  // the 100 ms wink every 3 s
  CHECK(!o.green);
}

int main() {
  happy_path();
  holdup_timer();
  crank_dip_is_ignored();
  no_timer();
  soft_cutoff_by_temperature();
  usb_only_bench();
  probe_late_at_start();
  faults();
  cautions();
  led_patterns();
  if (failures) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("all checks passed\n");
  return 0;
}

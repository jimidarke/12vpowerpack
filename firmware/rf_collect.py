#!/usr/bin/env python3
"""Measure one rftest configuration: RSSI, MQTT delivery and ping.

Waits for a fresh retained powerpack-rf/boot message (the caller clears it
before flashing), then for DURATION seconds records every powerpack-rf/seq
message and pings the device from this machine at 5 Hz. Prints one JSON line.

    rf_collect.py LABEL [DURATION] [BOOT_TIMEOUT]
"""
import json
import statistics
import subprocess
import sys
import threading
import time

import paho.mqtt.client as mqtt

BROKER = "192.168.1.40"
if sys.argv[1] == "--clear":
    # Clear the retained boot and scan reports before flashing a new config.
    c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"rf-clear-{int(time.time())}")
    c.connect(BROKER, 1883, 30)
    c.loop_start()
    for t in ("powerpack-rf/boot", "powerpack-rf/sensor/scan/state"):
        c.publish(t, b"", qos=1, retain=True).wait_for_publish()
    c.loop_stop()
    sys.exit(0)

label = sys.argv[1]
duration = int(sys.argv[2]) if len(sys.argv) > 2 else 120
boot_timeout = int(sys.argv[3]) if len(sys.argv) > 3 else 90

boot = {}
seqs = []  # (arrival time, seq, rssi, disc, adv)
scan = {}
got_boot = threading.Event()


def on_message(client, userdata, m):
    payload = m.payload.decode(errors="replace")
    if m.topic == "powerpack-rf/boot" and payload:
        boot.update(json.loads(payload))
        boot["_t"] = time.time()
        got_boot.set()
    elif m.topic == "powerpack-rf/sensor/scan/state" and payload:
        scan["text"] = payload
    elif m.topic == "powerpack-rf/seq" and got_boot.is_set():
        s, r, d, a = (int(x) for x in payload.split(","))
        seqs.append((time.time(), s, r, d, a))


c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"rf-collect-{int(time.time())}")
c.on_message = on_message
c.connect(BROKER, 1883, 30)
c.subscribe([("powerpack-rf/boot", 0), ("powerpack-rf/seq", 0), ("powerpack-rf/sensor/scan/state", 0)])
c.loop_start()

t0 = time.time()
if not got_boot.wait(boot_timeout):
    c.loop_stop()
    print(json.dumps({"label": label, "error": f"no boot report within {boot_timeout} s"}))
    sys.exit(1)
boot_wait = time.time() - t0

ping_count = duration * 5
ping = subprocess.run(
    ["ping", "-n", "-q", "-i", "0.2", "-W", "1", "-c", str(ping_count), boot["ip"]],
    capture_output=True, text=True,
)
c.loop_stop()

out = {"label": label, **{k: v for k, v in boot.items() if not k.startswith("_")}}
out["boot_wait_s"] = round(boot_wait, 1)

rssi = [r for _, _, r, _, _ in seqs if r != 0]
if rssi:
    q = statistics.quantiles(rssi, n=20) if len(rssi) >= 20 else [min(rssi)] * 19
    out.update(
        rssi_n=len(rssi),
        rssi_mean=round(statistics.mean(rssi), 1),
        rssi_median=statistics.median(rssi),
        rssi_min=min(rssi),
        rssi_p05=q[0],
        rssi_max=max(rssi),
        rssi_sd=round(statistics.pstdev(rssi), 2),
    )
if seqs:
    s_first, s_last = seqs[0][1], seqs[-1][1]
    expected = s_last - s_first + 1
    out["mqtt_expected"] = expected
    out["mqtt_received"] = len({s for _, s, _, _, _ in seqs})
    out["mqtt_loss_pct"] = round(100 * (1 - out["mqtt_received"] / expected), 2)
    gaps = [b[0] - a[0] for a, b in zip(seqs, seqs[1:])]
    out["mqtt_gap_max_s"] = round(max(gaps), 2) if gaps else None
    out["disconnects"] = seqs[-1][3] - seqs[0][3]
    out["ble_adv_per_s"] = round(sum(a for *_, a in seqs) / len(seqs), 1)

# ping summary: "600 packets transmitted, 598 received, 0.333333% packet loss"
# and "rtt min/avg/max/mdev = a/b/c/d ms"
for line in ping.stdout.splitlines():
    if "packets transmitted" in line:
        parts = line.split(",")
        out["ping_sent"] = int(parts[0].split()[0])
        out["ping_recv"] = int(parts[1].split()[0])
        out["ping_loss_pct"] = round(100 * (1 - out["ping_recv"] / out["ping_sent"]), 2)
    if line.startswith("rtt"):
        mn, avg, mx, md = (float(x) for x in line.split("=")[1].split()[0].split("/"))
        out.update(ping_min_ms=mn, ping_avg_ms=avg, ping_max_ms=mx, ping_mdev_ms=md)

if "text" in scan:
    out["scan"] = scan["text"].strip().replace("\n", "; ")
print(json.dumps(out), flush=True)

#!/usr/bin/env python3
"""Table of an rf_matrix.sh results file: rf_summary.py RESULTS.jsonl"""
import json
import sys

rows = [json.loads(l) for l in open(sys.argv[1]) if l.strip()]
hdr = ("run", "AP (last 3) ch", "RSSI mean", "p05", "min", "sd", "MQTT loss %", "max gap s",
       "ping loss %", "ping avg ms", "ping max ms", "disc", "BLE adv/s", "Wi-Fi ms")
print("| " + " | ".join(hdr) + " |")
print("|" + "---|" * len(hdr))
for r in rows:
    if "error" in r:
        print(f"| {r['label']} | {r['error']} |" + " |" * (len(hdr) - 2))
        continue
    ap = f"{r.get('bssid', '?')[-8:]} {r.get('channel', '?')}"
    cells = (r["label"], ap, r.get("rssi_mean"), r.get("rssi_p05"), r.get("rssi_min"), r.get("rssi_sd"),
             r.get("mqtt_loss_pct"), r.get("mqtt_gap_max_s"), r.get("ping_loss_pct"), r.get("ping_avg_ms"),
             r.get("ping_max_ms"), r.get("disconnects"), r.get("ble_adv_per_s"), r.get("wifi_ms"))
    print("| " + " | ".join("" if c is None else str(c) for c in cells) + " |")

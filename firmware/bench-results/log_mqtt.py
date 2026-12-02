# Log the powerpack's MQTT readings to CSV, one row per 10 s.
#   ../../.venv/bin/python log_mqtt.py out.csv
import csv, sys, time, threading, paho.mqtt.client as mqtt
COLS = ["sys_voltage", "load_voltage", "battery_voltage__adc_", "car_feed_voltage", "input_current",
        "output_current", "output_power", "battery_current", "energy_on_battery", "battery_temperature",
        "esp32_temperature", "hold-up_remaining", "led_code", "status"]
latest = {}
def on_msg(c, u, m):
    parts = m.topic.split("/")
    if len(parts) == 4 and parts[0] == "powerpack" and parts[3] == "state":
        latest[parts[2]] = m.payload.decode(errors="replace")
    elif m.topic == "powerpack/shutdown":
        latest["shutdown"] = m.payload.decode(errors="replace")
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
c.on_message = on_msg
c.connect("192.168.1.40", 1883); c.subscribe("powerpack/#"); c.loop_start()
time.sleep(12)
with open(sys.argv[1], "a", newline="") as f:
    w = csv.writer(f)
    if f.tell() == 0: w.writerow(["time"] + COLS)
    while True:
        w.writerow([time.strftime("%Y-%m-%d %H:%M:%S")] + [latest.get(k, "") for k in COLS]); f.flush()
        time.sleep(10)

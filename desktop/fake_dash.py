"""Software stand-in for the dash's USB protocol (for testing the app without hardware).

Mirrors src/settings/config_link.cpp: same keys, ranges and replies.
Run the app against it with:  python greencar_config.py  (then see test_app.py)
"""
from __future__ import annotations

import hashlib
from collections import deque

N, P = -1e9, 1e9


def _items():
    it = []

    def add(key, t, lo, hi, val, group, label, unit="", help_=""):
        it.append([key, t, lo, hi, val, group, label, unit, help_])

    names = ["Vansh Joishar", "Erick Palka", "Riley Ferris", "Driver 1", "Driver 2", "Driver 3", "Test", ""]
    for i, n in enumerate(names):
        add(f"driver.{i}", "S", 0, 23, n, "Drivers", "Driver", "", "Shown in the boot menu in this order. Empty = unused.")
    add("rpm.bar_max", "I", 3000, 20000, "12000", "Shift lights", "RPM bar full scale", "rpm",
        "RPM at which the shift-light bar is completely lit.")
    add("rpm.shift_warn", "I", 1000, 20000, "9500", "Shift lights", "Shift warning", "rpm",
        "Bar segments above this turn red; RPM number turns amber.")
    add("rpm.shift_flash", "I", 1000, 20000, "10500", "Shift lights", "Shift now (flash)", "rpm", "Whole bar flashes: shift.")
    rows = [  # id, label, unit, lo, hi, (on, wl, wh, cl, ch, hy)
        ("COOLANT", "Coolant temp", "C", -40, 200, (1, N, 98, N, 105, 2)),
        ("INTAKE", "Intake air temp", "C", -40, 150, (1, N, 48, N, 60, 2)),
        ("BATTERY", "Battery voltage", "V", 0, 20, (1, 12, 14.9, 11.7, 15.3, 0.2)),
        ("AFR", "Air/fuel ratio", "", 5, 25, (0, 11.5, 15.2, 10.5, 16.5, 0.2)),
        ("MAP", "Manifold pressure", "kPa", 0, 400, (0, N, 100, N, 105, 3)),
        ("TPS", "Throttle position", "%", 0, 100, (0, N, 100, N, 100, 2)),
        ("ADVANCE", "Ignition advance", "deg", -20, 80, (0, N, 40, N, 50, 1)),
        ("INJ_PW", "Injector pulse width", "ms", 0, 50, (0, N, 15, N, 18, 0.3)),
        ("BARO", "Barometric pressure", "kPa", 50, 120, (0, 75, 110, 70, 115, 1)),
        ("INJ_DUTY", "Injector duty", "%", 0, 120, (1, N, 85, N, 95, 2)),
        ("FUEL_LEFT", "Fuel left", "L", 0, 50, (1, 1, P, 0.5, P, 0.05)),
        ("FUEL_TIME", "Fuel time left", "min", 0, 600, (1, 5, P, 2, P, 0.5)),
    ]
    for rid, label, unit, lo, hi, v in rows:
        on, wl, wh, cl, ch, hy = v
        add(f"lim.{rid}.on", "B", 0, 1, str(on), "Warning limits", label, unit, "Off = never warns.")
        for suf, val, txt in (("warn_low", wl, "Warn low"), ("warn_high", wh, "Warn high"),
                              ("crit_low", cl, "Critical low"), ("crit_high", ch, "Critical high")):
            add(f"lim.{rid}.{suf}", "O", lo, hi, "off" if val in (N, P) else f"{val:g}", "Warning limits", label, unit, txt)
        add(f"lim.{rid}.hyst", "F", 0, hi - lo, f"{hy:g}", "Warning limits", label, unit, "Hysteresis")
    add("fuel.inj_flow", "F", 50, 2000, "287", "Fuel", "Injector flow", "cc/min", "One injector's flow (lb/hr x 10.5).")
    add("fuel.inj_dead", "F", 0, 3, "0.9", "Fuel", "Injector opening time", "ms", "TunerStudio: Injector Open Time at 13.2 V.")
    add("fuel.batt_corr", "F", 0, 1, "0.2", "Fuel", "Battery voltage correction", "ms/V", "")
    add("fuel.bank1", "I", 1, 4, "1", "Fuel", "Injectors on INJ1", "", "")
    add("fuel.bank2", "I", 0, 4, "1", "Fuel", "Injectors on INJ2", "", "0 if INJ2 is unused.")
    add("fuel.pulses", "F", 0.5, 8, "2", "Fuel", "Firings per injector per cycle", "", "")
    add("fuel.cal", "F", 0.5, 2, "1", "Fuel", "Calibration factor", "x", "")
    add("fuel.tank", "F", 0, 50, "0", "Fuel", "Tank size", "L", "0 = unknown.")
    add("ctl.driver_hold", "I", 300, 5000, "1000", "Controls", "Driver menu: hold to select", "ms")
    add("ctl.driver_timeout", "I", 5, 120, "20", "Controls", "Driver menu: auto-select after", "s")
    add("ctl.egg_hold", "I", 500, 5000, "1500", "Controls", "Hidden menu: hold to play/exit", "ms")
    add("ctl.secret_hold", "I", 2000, 15000, "5000", "Controls", "Hidden menu: hold to open", "ms")
    add("disp.units", "C", 0, 1, "1", "Display", "Units", "Metric (C, kPa, L);US (F, psi, gal)",
        "Units on the dash screen and in this app.")
    add("log.row_ms", "I", 20, 1000, "50", "Logging", "Data CSV row interval", "ms",
        "50 ms = 20 rows/s. The CAN CSV always logs every frame.")
    return it


class FakeDashSerial:
    """Duck-types the parts of serial.Serial that DashLink uses."""

    def __init__(self, engine_running=False):
        self.items = _items()
        self.defaults = [list(r) for r in self.items]
        self.out: deque[bytes] = deque([b"GreenCar Dash booting\n", b"[SD] Card mounted, 30436 MB\n"])
        self.is_open = True
        self.engine_running = engine_running
        self.edit = None
        self.saves = 0
        self.sent: list[str] = []
        self.ota_left = 0            # firmware bytes still expected after $OTA
        self.ota_md5 = ""
        self.ota_data = b""
        self.ota_done = 0

    def _reply(self, s):
        self.out.append((s + "\n").encode())

    def write(self, data: bytes):
        if self.ota_left:                       # firmware update: raw bytes, not lines
            self.ota_data += data
            self.ota_left -= len(data)
            if self.ota_left <= 0:
                if hashlib.md5(self.ota_data).hexdigest() == self.ota_md5:
                    self.ota_done += 1
                    self._reply("$OK OTA DONE")
                else:
                    self._reply("$ERR OTA MD5 Check Failed")
            return len(data)
        for line in data.decode().splitlines():
            self.sent.append(line)
            self._handle(line.strip())
        return len(data)

    def readline(self):
        return self.out.popleft() if self.out else b""

    def close(self):
        self.is_open = False

    def _handle(self, line):
        cmd, _, arg = line.partition(" ")
        if cmd == "$HELLO":
            self._reply("$HELLO GreenCarDash|2.2|Oct 22 2026 23:10:00|sim=0")
        elif cmd == "$STATUS":
            self._reply(f"$STATUS linked=1 rpm={4200 if self.engine_running else 0} "
                        f"running={int(self.engine_running)} driver=Vansh Joishar")
        elif cmd in ("$LIST", "$LISTDEFAULTS"):
            rows = self.items if cmd == "$LIST" else self.defaults
            us = next(r[4] for r in self.items if r[0] == "disp.units") == "1"
            us_label = {"C": "F", "kPa": "psi", "L": "gal"}    # labels only: the fake skips value maths
            for r in rows:
                parts = [r[0], r[1], f"{r[2]:g}", f"{r[3]:g}"] + [str(x) for x in r[4:]]
                if us and r[1] != "C":
                    parts[7] = us_label.get(parts[7], parts[7])
                self._reply("$ITEM " + "|".join(parts))
            self._reply(f"$END {len(rows)}")
        elif cmd == "$BEGIN":
            self.edit = {r[0]: r[4] for r in self.items}
            self._reply("$OK BEGIN")
        elif cmd == "$SET":
            key, _, val = arg.partition(" ")
            row = next((r for r in self.items if r[0] == key), None)
            if self.edit is None:
                self._reply(f"$ERR SET {key}: send $BEGIN first")
            elif row is None:
                self._reply(f"$ERR SET {key}: unknown setting")
            else:
                err = self._check(row, val)
                if err:
                    self._reply(f"$ERR SET {key}: {err}")
                else:
                    self.edit[key] = val if row[1] != "O" or val else "off"
                    self._reply(f"$OK {key}")
        elif cmd == "$SAVE":
            if self.edit is None:
                self._reply("$ERR SAVE send $BEGIN first")
            elif self.engine_running:
                self._reply("$ERR SAVE engine is running - stop it to change settings")
            elif float(self.edit["rpm.shift_warn"]) >= float(self.edit["rpm.shift_flash"]):
                self._reply("$ERR SAVE shift warn must be below shift flash")
            else:
                for r in self.items:
                    r[4] = self.edit[r[0]]
                self.edit = None
                self.saves += 1
                self._reply("$OK SAVED")
                self._reply("[CFG] Settings saved from laptop")
        elif cmd == "$TIME":
            self._reply("$OK TIME")
        elif cmd == "$OTA":
            size, _, md5 = arg.partition(" ")
            if self.engine_running:
                self._reply("$ERR OTA engine is running - stop it first")
            else:
                self.ota_left, self.ota_md5, self.ota_data = int(size), md5, b""
                self._reply("$OK OTA READY")

    @staticmethod
    def _check(row, val):
        t, lo, hi = row[1], row[2], row[3]
        if t == "S":
            return "too long" if len(val) > hi else None
        if t == "B":
            return None if val in ("0", "1") else "must be 0 or 1"
        if t == "O" and val in ("off", ""):
            return None
        try:
            f = int(val) if t in ("I", "C") else float(val)
        except ValueError:
            return "not a number"
        return None if lo <= f <= hi else "out of range"

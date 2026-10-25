"""Headless test of the settings app against fake_dash.py. Saves screenshots to argv[1]."""
import os
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtWidgets import QApplication, QMessageBox  # noqa: E402

import greencar_config as app_mod  # noqa: E402
from fake_dash import FakeDashSerial  # noqa: E402

out_dir = sys.argv[1] if len(sys.argv) > 1 else "."
messages = []
# Record message boxes instead of blocking.
QMessageBox.information = staticmethod(lambda *a, **k: messages.append(("info", a[2])) or QMessageBox.Ok)
QMessageBox.warning = staticmethod(lambda *a, **k: messages.append(("warn", a[2])) or QMessageBox.Ok)
QMessageBox.question = staticmethod(lambda *a, **k: QMessageBox.Yes)

qapp = QApplication(sys.argv)
# Pretend to be a 1080p laptop (usable height ~1032 px) so the scaling is exercised.
SCREEN_W, SCREEN_H = int(os.environ.get("TEST_SCREEN_W", 1920)), int(os.environ.get("TEST_SCREEN_H", 1032))
font_px = app_mod.setup_scaling(qapp, SCREEN_H)
print(f"screen {SCREEN_W}x{SCREEN_H}: font {font_px}px")
app_mod.dark_palette(qapp)
w = app_mod.MainWindow()
w.resize(round(SCREEN_W * app_mod.WINDOW_W_RATIO), round(SCREEN_H * app_mod.WINDOW_H_RATIO))
w.show()
qapp.processEvents()
w.grab().save(os.path.join(out_dir, "app_0_start.png"))

# "Connect" to the fake dash
import dash_link  # noqa: E402
fake = FakeDashSerial()


class PortStub:
    def __init__(self):
        self.port = None
    def open(self):
        pass
    def __getattr__(self, name):
        return getattr(fake, name)


dash_link.serial.Serial = PortStub
w.port_box.clear()
w.port_box.addItem("COM9 - fake dash", "COM9")
w._toggle_connect()
assert w.hello and w.hello.version == "2.2" and w.hello.build == "Oct 22 2026 23:10:00", w.hello
qapp.processEvents()
assert w.items, "no items read"
assert w.dirty_label.text() == "Matches the dash", w.dirty_label.text()
tab_names = [w.tabs.tabText(i) for i in range(w.tabs.count())]
print("tabs:", tab_names)
for i in range(w.tabs.count()):
    w.tabs.setCurrentIndex(i)
    qapp.processEvents()
    w.grab().save(os.path.join(out_dir, f"app_tab{i}_{tab_names[i].replace(' ', '_')}.png"))

# Edit: rename a driver, change a limit, set tank size, then save
w.drivers.list.item(3).setText("Sam Lee")
cool = next(f for f in w.fields if f.item.key == "lim.COOLANT.warn_high")
cool.widget.setText("96")
tank = next(f for f in w.fields if f.item.key == "fuel.tank")
tank.widget.setValue(6.5)
qapp.processEvents()
print("dirty:", w.dirty_label.text())
w.tabs.setCurrentIndex(tab_names.index("Warning limits"))
qapp.processEvents()
w.grab().save(os.path.join(out_dir, "app_edit_limits.png"))
w._save()
assert fake.saves == 1, messages
row = {r[0]: r[4] for r in fake.items}
assert row["driver.3"] == "Sam Lee" and row["lim.COOLANT.warn_high"] == "96" and row["fuel.tank"] == "6.5", row
assert row["lim.COOLANT.warn_low"] == "off"
print("after save:", w.dirty_label.text())

# Bad input is caught before sending
cool.widget.setText("abc")
w._save()
assert messages[-1][0] == "warn" and "not a number" in messages[-1][1], messages[-1]
cool.widget.setText("96")

# Dash-side rejection is shown
warn = next(f for f in w.fields if f.item.key == "rpm.shift_warn")
warn.widget.setValue(11000)
w._save()
assert "shift warn must be below shift flash" in messages[-1][1], messages[-1]
warn.widget.setValue(9500)

# Engine running: save disabled
fake.engine_running = True
w._poll_status()
assert not w.save_btn.isEnabled()
w.grab().save(os.path.join(out_dir, "app_engine_running.png"))
fake.engine_running = False
w._poll_status()

# Profile round trip
path = os.path.join(out_dir, "profile.json")
import json  # noqa: E402
w_values = w.values()
with open(path, "w") as f:
    json.dump({"values": w_values, "items": [it.to_dict() for it in w.items]}, f)
# Units: dash starts in US; switch to metric, save, and the labels must follow.
def unit_of(key):
    return next(it.unit for it in w.items if it.key == key)


assert unit_of("lim.COOLANT.warn_high") == "F", unit_of("lim.COOLANT.warn_high")
units_field = next(f for f in w.fields if f.item.key == "disp.units")
assert units_field.get() == "1"
w.tabs.setCurrentIndex(tab_names.index("Display"))
qapp.processEvents()
w.grab().save(os.path.join(out_dir, "app_units_us.png"))
units_field.widget.setCurrentIndex(0)
w._save()
assert unit_of("lim.COOLANT.warn_high") == "C", "labels did not switch to metric"
assert unit_of("fuel.tank") == "L"
assert w.tabs.tabText(w.tabs.currentIndex()) == "Display", "open tab was lost"
assert w.dirty_label.text() == "Matches the dash", w.dirty_label.text()
print("units switch OK")

# A profile saved in other units is refused (the one above was saved in US).
app_mod.QFileDialog.getOpenFileName = staticmethod(lambda *a, **k: (path, ""))
before = len(messages)
w._import()
assert len(messages) == before + 1 and "saved in US units" in messages[-1][1], messages[-1]
print("profile units check OK")

print("dash log lines:", w.log.blockCount())
print("messages:", [m[1][:60] for m in messages])
print("ALL OK")

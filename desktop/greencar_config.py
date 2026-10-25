"""GreenCar Dash settings app.

Plug the dash into the laptop over USB-C, pick its port and press Connect.
The dash describes its own settings, so this window is built from what it sends.
Build the .exe with build_exe.bat.
"""
from __future__ import annotations

import json
import os
import re
import sys
from datetime import datetime

from PySide6.QtCore import Qt, QTimer
from PySide6.QtGui import QColor, QFont, QIcon, QPalette, QPixmap
from PySide6.QtWidgets import (
    QAbstractItemView, QApplication, QCheckBox, QComboBox, QDoubleSpinBox, QFileDialog, QFormLayout,
    QFrame, QHBoxLayout, QHeaderView, QLabel, QLineEdit, QListWidget,
    QListWidgetItem, QMainWindow, QMessageBox, QPlainTextEdit, QProgressDialog, QPushButton,
    QScrollArea, QSpinBox, QTableWidget, QTabWidget, QVBoxLayout, QWidget,
)

from dash_link import DashError, DashLink, Hello, Item, find_ports

APP_NAME = "GreenCar Dash Settings"
PROFILE_FORMAT = 1
NAME_RE = re.compile(r"^[A-Za-z0-9 .'\-]*$")   # same rule as the firmware (no commas: CSV)
CHANGED_STYLE = "background:#4a3d12;"
ACCENT = "#37c2e2"
UNITS_KEY = "disp.units"     # 0 = metric, 1 = US; values and labels from the dash follow it

# ---- Sizing: everything scales with the laptop screen, not fixed pixels -------------
# Body text height as a fraction of the screen's usable height. 2% -> about 21 px on a
# 1080p screen, 28 px on 1440p. Raise or lower this one number to resize the whole app.
FONT_SCREEN_RATIO = 0.020
WINDOW_W_RATIO, WINDOW_H_RATIO = 0.80, 0.85   # starting window size, fraction of screen
DESIGN_FONT_PX = 12      # font size the layout numbers below were designed for
_scale = 1.0             # set by setup_scaling() before any window is built


def ui(px: float) -> int:
    """Scale a layout size (designed for a 12 px font) to the current screen."""
    return max(1, round(px * _scale))


def setup_scaling(app: QApplication, screen_h: int | None = None) -> int:
    """Pick the font size from the screen height (or screen_h, for tests); return it in px."""
    global _scale
    screen = app.primaryScreen()
    h = screen_h or (screen.availableGeometry().height() if screen else 1000)
    font_px = max(12, round(h * FONT_SCREEN_RATIO))
    _scale = font_px / DESIGN_FONT_PX
    f = app.font()
    f.setPixelSize(font_px)
    app.setFont(f)
    return font_px


def resource(name: str) -> str:
    base = getattr(sys, "_MEIPASS", os.path.dirname(os.path.abspath(__file__)))
    return os.path.join(base, name)


def fmt_float(v: float) -> str:
    """Match the firmware's %g so unchanged values compare equal."""
    return f"{v:g}"


# --------------------------------------------------------------------------- editors
class Field:
    """One setting <-> one widget."""

    def __init__(self, item: Item, on_change):
        self.item = item
        t = item.type
        if t == "I":
            w = QSpinBox()
            w.setRange(int(item.lo), int(item.hi))
            w.setSingleStep(max(1, int((item.hi - item.lo) / 200)))
            w.valueChanged.connect(on_change)
        elif t == "F":
            w = QDoubleSpinBox()
            span = item.hi - item.lo
            w.setDecimals(1 if span >= 100 else 2 if span >= 10 else 3)
            w.setRange(item.lo, item.hi)
            w.setSingleStep(0.1 if item.hi - item.lo <= 20 else 1.0)
            w.valueChanged.connect(on_change)
        elif t == "B":
            w = QCheckBox()
            w.toggled.connect(on_change)
        elif t == "C":   # choice: options are sent in the unit field, separated by ';'
            w = QComboBox()
            w.addItems(item.unit.split(";"))
            w.currentIndexChanged.connect(on_change)
        else:  # O (blank = off) and S
            w = QLineEdit()
            if t == "O":
                w.setPlaceholderText("off")
                w.setAlignment(Qt.AlignCenter)
            w.textChanged.connect(on_change)
        w.setToolTip(item.help or item.label)
        self.widget = w
        self.set(item.value)

    def set(self, value: str):
        w, t = self.widget, self.item.type
        w.blockSignals(True)
        try:
            if t == "I":
                w.setValue(int(float(value)))
            elif t == "F":
                w.setValue(float(value))
            elif t == "B":
                w.setChecked(value == "1")
            elif t == "C":
                w.setCurrentIndex(int(float(value)))
            elif t == "O":
                w.setText("" if value == "off" else value)
            else:
                w.setText(value)
        finally:
            w.blockSignals(False)

    def get(self) -> str:
        w, t = self.widget, self.item.type
        if t == "I":
            return str(w.value())
        if t == "F":
            return fmt_float(round(w.value(), 3))
        if t == "B":
            return "1" if w.isChecked() else "0"
        if t == "C":
            return str(w.currentIndex())
        text = w.text().strip()
        if t == "O":
            if not text or text.lower() == "off":
                return "off"
            try:
                return fmt_float(float(text))
            except ValueError:
                return text            # rejected by check()
        return text

    def check(self) -> str | None:
        """Problem with the typed value, or None."""
        if self.item.type != "O":
            return None
        v = self.get()
        if v == "off":
            return None
        try:
            f = float(v)
        except ValueError:
            return f"'{v}' is not a number"
        if not self.item.lo <= f <= self.item.hi:
            return f"{f:g} is outside {self.item.lo:g} to {self.item.hi:g}"
        return None

    def mark(self, changed: bool):
        self.widget.setStyleSheet(CHANGED_STYLE if changed else "")


class DriversTab(QWidget):
    """Ordered list of names (the dash's driver.N slots)."""

    def __init__(self, items: list[Item], on_change):
        super().__init__()
        self.items = items
        self.on_change = on_change
        self.max_len = int(items[0].hi) if items else 23
        lay = QVBoxLayout(self)
        intro = QLabel(
            f"Names shown in the boot menu, top to bottom (up to {len(items)}). The dash starts on whoever "
            "drove last. A driver called <b>Test</b> is shown in amber.<br>"
            "Allowed: letters, numbers, spaces and . - ' (no commas: the name goes into the CSV logs).")
        intro.setWordWrap(True)
        lay.addWidget(intro)
        row = QHBoxLayout()
        self.list = QListWidget()
        self.list.setDragDropMode(QAbstractItemView.InternalMove)
        self.list.model().rowsMoved.connect(lambda *a: self.on_change())
        self.list.itemChanged.connect(self._edited)
        f = self.list.font()
        f.setPixelSize(ui(16))
        self.list.setFont(f)
        row.addWidget(self.list, 1)
        buttons = QVBoxLayout()
        for text, fn in (("Add", self.add), ("Remove", self.remove), ("Move up", lambda: self.move(-1)),
                         ("Move down", lambda: self.move(1))):
            b = QPushButton(text)
            b.clicked.connect(fn)
            buttons.addWidget(b)
        buttons.addStretch(1)
        row.addLayout(buttons)
        lay.addLayout(row, 1)
        self.set({it.key: it.value for it in items})

    def _new_row(self, name: str):
        it = QListWidgetItem(name)
        it.setFlags(it.flags() | Qt.ItemIsEditable | Qt.ItemIsDragEnabled)
        self.list.addItem(it)
        return it

    def _edited(self, it: QListWidgetItem):
        name = re.sub(r"\s+", " ", it.text()).strip()[: self.max_len]
        if name != it.text():
            self.list.blockSignals(True)
            it.setText(name)
            self.list.blockSignals(False)
        self.on_change()

    def add(self):
        if self.list.count() >= len(self.items):
            QMessageBox.information(self, APP_NAME, f"The dash menu holds {len(self.items)} names.")
            return
        it = self._new_row(f"Driver {self.list.count() + 1}")
        self.list.setCurrentItem(it)
        self.list.editItem(it)
        self.on_change()

    def remove(self):
        row = self.list.currentRow()
        if row >= 0:
            self.list.takeItem(row)
            self.on_change()

    def move(self, step: int):
        row = self.list.currentRow()
        to = row + step
        if row < 0 or not 0 <= to < self.list.count():
            return
        it = self.list.takeItem(row)
        self.list.insertItem(to, it)
        self.list.setCurrentRow(to)
        self.on_change()

    def names(self) -> list[str]:
        return [n for n in (self.list.item(i).text().strip() for i in range(self.list.count())) if n]

    def set(self, values: dict[str, str]):
        self.list.blockSignals(True)
        self.list.clear()
        for it in self.items:
            if values.get(it.key, ""):
                self._new_row(values[it.key])
        self.list.blockSignals(False)

    def get(self) -> dict[str, str]:
        names = self.names()
        return {it.key: (names[i] if i < len(names) else "") for i, it in enumerate(self.items)}

    def check(self) -> str | None:
        names = self.names()
        if not names:
            return "Add at least one driver."
        for n in names:
            if not NAME_RE.match(n):
                return f"Driver name '{n}' has characters the dash can't use (letters, numbers, space . - ' only)."
        lower = [n.lower() for n in names]
        if len(set(lower)) != len(lower):
            return "Two drivers have the same name."
        return None

    def mark(self, device: dict[str, str]):
        changed = self.get() != {it.key: device.get(it.key, "") for it in self.items}
        self.list.setStyleSheet(f"QListWidget{{{CHANGED_STYLE}}}" if changed else "")
        return changed


class LimitsTab(QWidget):
    """lim.<ID>.on / warn_low / warn_high / crit_low / crit_high / hyst as a table."""

    COLS = [("on", "On"), ("warn_low", "Warn low"), ("warn_high", "Warn high"),
            ("crit_low", "Critical low"), ("crit_high", "Critical high"), ("hyst", "Hysteresis")]

    def __init__(self, items: list[Item], on_change):
        super().__init__()
        lay = QVBoxLayout(self)
        intro = QLabel(
            "<b>Warning</b> turns the tile amber, <b>Critical</b> makes it flash red. Leave a box empty to turn "
            "that threshold off. Hysteresis is how far the value must come back before the warning clears.<br>"
            "RPM is set on the <i>Shift lights</i> tab.")
        intro.setWordWrap(True)
        lay.addWidget(intro)
        rows: dict[str, dict[str, Item]] = {}
        for it in items:
            _, ch, field = it.key.split(".", 2)
            rows.setdefault(ch, {})[field] = it
        self.fields: list[Field] = []
        table = QTableWidget(len(rows), len(self.COLS) + 1)
        table.setHorizontalHeaderLabels(["Channel"] + [c[1] for c in self.COLS])
        table.verticalHeader().setVisible(False)
        table.setSelectionMode(QAbstractItemView.NoSelection)
        table.horizontalHeader().setSectionResizeMode(0, QHeaderView.Stretch)
        for c in range(1, len(self.COLS) + 1):
            table.horizontalHeader().setSectionResizeMode(c, QHeaderView.ResizeToContents)
        for r, (ch, fields) in enumerate(rows.items()):
            any_item = next(iter(fields.values()))
            unit = f"  ({any_item.unit})" if any_item.unit else ""
            name = QLabel(f"  {any_item.label}{unit}")
            table.setCellWidget(r, 0, name)
            for c, (suffix, _) in enumerate(self.COLS, start=1):
                it = fields.get(suffix)
                if not it:
                    continue
                f = Field(it, on_change)
                if suffix == "on":
                    holder = QWidget()
                    h = QHBoxLayout(holder)
                    h.setContentsMargins(0, 0, 0, 0)
                    h.setAlignment(Qt.AlignCenter)
                    h.addWidget(f.widget)
                    table.setCellWidget(r, c, holder)
                else:
                    f.widget.setMinimumWidth(ui(90))
                    table.setCellWidget(r, c, f.widget)
                self.fields.append(f)
            table.setRowHeight(r, ui(34))
        lay.addWidget(table, 1)


class FormTab(QWidget):
    def __init__(self, items: list[Item], on_change):
        super().__init__()
        outer = QVBoxLayout(self)
        form = QFormLayout()
        form.setLabelAlignment(Qt.AlignRight)
        form.setHorizontalSpacing(ui(16))
        form.setVerticalSpacing(ui(10))
        self.fields: list[Field] = []
        for it in items:
            f = Field(it, on_change)
            f.widget.setMinimumWidth(ui(140))
            row = QHBoxLayout()
            row.setSpacing(ui(10))
            row.addWidget(f.widget)
            unit = QLabel("" if it.type == "C" else it.unit)
            unit.setMinimumWidth(ui(48))
            row.addWidget(unit)
            if it.help:
                hint = QLabel(it.help)
                hint.setStyleSheet("color:#8f9bb0;")
                row.addWidget(hint, 1)
            else:
                row.addStretch(1)
            form.addRow(it.label + ":", row)
            self.fields.append(f)
        outer.addLayout(form)
        outer.addStretch(1)


# --------------------------------------------------------------------------- main window
class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle(APP_NAME)
        screen = QApplication.primaryScreen()
        if screen:
            g = screen.availableGeometry()
            self.resize(round(g.width() * WINDOW_W_RATIO), round(g.height() * WINDOW_H_RATIO))
            self.move(g.x() + (g.width() - self.width()) // 2, g.y() + (g.height() - self.height()) // 2)
        else:
            self.resize(ui(1100), ui(720))
        self.link = DashLink(log=self._dash_log)
        self.hello: Hello | None = None
        self.items: list[Item] = []
        self.device: dict[str, str] = {}      # values currently stored on the dash
        self.fields: list[Field] = []
        self.drivers: DriversTab | None = None
        self.engine_running = False
        self.busy = False

        central = QWidget()
        root = QVBoxLayout(central)
        root.addLayout(self._build_top())
        self.tabs = QTabWidget()
        self.log = QPlainTextEdit()
        self.log.setReadOnly(True)
        self.log.setMaximumBlockCount(2000)
        mono = QFont("Consolas")
        mono.setPixelSize(ui(12))
        self.log.setFont(mono)
        self._show_placeholder()
        root.addWidget(self.tabs, 1)
        root.addLayout(self._build_bottom())
        self.setCentralWidget(central)

        self.status_timer = QTimer(self)
        self.status_timer.timeout.connect(self._poll_status)
        self.status_timer.start(2000)
        self._refresh_ports()
        self._update_buttons()

    # ---- layout ----
    def _build_top(self):
        bar = QHBoxLayout()
        logo = QLabel()
        pix = QPixmap(resource("logo.png"))
        if not pix.isNull():
            logo.setPixmap(pix.scaledToHeight(ui(44), Qt.SmoothTransformation))
        bar.addWidget(logo)
        title = QLabel("GreenCar Dash")
        title.setStyleSheet(f"font-size:{ui(18)}px;font-weight:bold;")
        bar.addWidget(title)
        bar.addSpacing(20)
        self.port_box = QComboBox()
        self.port_box.setMinimumWidth(ui(320))
        bar.addWidget(self.port_box)
        refresh = QPushButton("Refresh")
        refresh.clicked.connect(self._refresh_ports)
        bar.addWidget(refresh)
        self.connect_btn = QPushButton("Connect")
        self.connect_btn.clicked.connect(self._toggle_connect)
        bar.addWidget(self.connect_btn)
        bar.addSpacing(12)
        self.conn_label = QLabel("Not connected")
        self.conn_label.setWordWrap(True)
        bar.addWidget(self.conn_label, 1)
        return bar

    def _build_bottom(self):
        bar = QHBoxLayout()
        self.read_btn = QPushButton("Read from dash")
        self.read_btn.clicked.connect(self._read)
        self.defaults_btn = QPushButton("Restore defaults")
        self.defaults_btn.clicked.connect(self._defaults)
        self.import_btn = QPushButton("Open profile...")
        self.import_btn.clicked.connect(self._import)
        self.export_btn = QPushButton("Save profile...")
        self.export_btn.clicked.connect(self._export)
        self.clock_btn = QPushButton("Set dash clock to laptop time")
        self.clock_btn.clicked.connect(self._sync_clock)
        for b in (self.read_btn, self.defaults_btn, self.import_btn, self.export_btn, self.clock_btn):
            bar.addWidget(b)
        bar.addStretch(1)
        self.dirty_label = QLabel("")
        bar.addWidget(self.dirty_label)
        self.save_btn = QPushButton("Save to dash")
        self.save_btn.setStyleSheet(f"QPushButton{{background:{ACCENT};color:#05070a;font-weight:bold;"
                                    f"padding:{ui(6)}px {ui(18)}px;border-radius:{ui(4)}px;}}"
                                    "QPushButton:disabled{background:#2a3340;color:#6b7686;}")
        self.save_btn.clicked.connect(self._save)
        bar.addWidget(self.save_btn)
        return bar

    def _show_placeholder(self):
        self.tabs.clear()
        msg = QLabel("Plug the dash into this laptop with a USB-C cable, choose its port above and press "
                     "<b>Connect</b>.<br><br>No dash? <b>Open profile...</b> lets you edit a saved settings file.")
        msg.setAlignment(Qt.AlignCenter)
        msg.setWordWrap(True)
        self.tabs.addTab(msg, "Start")
        self.tabs.addTab(self.log, "Dash messages")

    def _build_tabs(self, items: list[Item]):
        self.items = items
        self.fields = []
        self.drivers = None
        self.tabs.clear()
        groups: dict[str, list[Item]] = {}
        for it in items:
            groups.setdefault(it.group, []).append(it)
        for name, group in groups.items():
            if name == "Drivers":
                self.drivers = DriversTab(group, self._changed)
                tab = self.drivers
            elif name == "Warning limits":
                lt = LimitsTab(group, self._changed)
                self.fields += lt.fields
                tab = lt
            else:
                ft = FormTab(group, self._changed)
                self.fields += ft.fields
                scroll = QScrollArea()
                scroll.setWidgetResizable(True)
                scroll.setFrameShape(QFrame.NoFrame)
                scroll.setWidget(ft)
                tab = scroll
            self.tabs.addTab(tab, name)
        self.tabs.addTab(self.log, "Dash messages")

    # ---- values ----
    def values(self) -> dict[str, str]:
        out = {}
        if self.drivers:
            out.update(self.drivers.get())
        for f in self.fields:
            out[f.item.key] = f.get()
        return out

    def load_values(self, values: dict[str, str]):
        if self.drivers:
            self.drivers.set(values)
        for f in self.fields:
            if f.item.key in values:
                f.set(values[f.item.key])
        self._changed()

    def _changed(self, *_):
        n = 0
        if self.drivers and self.drivers.mark(self.device):
            n += 1
        for f in self.fields:
            changed = f.get() != self.device.get(f.item.key)
            f.mark(changed)
            n += changed
        if not self.items:
            self.dirty_label.setText("")
        elif not self.device:
            self.dirty_label.setText("Not read from a dash yet")
        else:
            self.dirty_label.setText(f"{n} unsaved change{'s' if n != 1 else ''}" if n else "Matches the dash")
        self._update_buttons()

    def _check(self) -> str | None:
        if self.drivers:
            err = self.drivers.check()
            if err:
                return err
        for f in self.fields:
            err = f.check()
            if err:
                return f"{f.item.label} ({f.item.key.split('.')[-1].replace('_', ' ')}): {err}"
        return None

    # ---- connection ----
    def _refresh_ports(self):
        current = self.port_box.currentData()
        self.port_box.clear()
        for dev, desc, is_dash in find_ports():
            label = f"{dev}  -  {desc}" + ("   (ESP32: likely the dash)" if is_dash else "")
            self.port_box.addItem(label, dev)
        if self.port_box.count() == 0:
            self.port_box.addItem("No serial ports found - plug in the dash", None)
        idx = self.port_box.findData(current)
        if idx >= 0:
            self.port_box.setCurrentIndex(idx)

    def _toggle_connect(self):
        if self.link.connected:
            self.link.close()
            self.hello = None
            self.conn_label.setText("Not connected")
            self.connect_btn.setText("Connect")
            self.device = {}
            self._changed()
            return
        port = self.port_box.currentData()
        if not port:
            QMessageBox.information(self, APP_NAME, "Plug in the dash and press Refresh.")
            return
        self.conn_label.setText(f"Connecting to {port}... (the dash may be booting)")
        QApplication.setOverrideCursor(Qt.WaitCursor)
        try:
            self.hello = self.link.open(port, pump=QApplication.processEvents)
        except (DashError, OSError) as e:
            QApplication.restoreOverrideCursor()
            self.conn_label.setText("Not connected")
            msg = str(e)
            if "PermissionError" in msg or "Access is denied" in msg:
                msg = (f"{port} is busy. Close the VS Code serial monitor (or any other program using the "
                       "port) and try again.")
            QMessageBox.warning(self, APP_NAME, msg)
            return
        QApplication.restoreOverrideCursor()
        self.connect_btn.setText("Disconnect")
        self._read()

    def _conn_text(self, status=None) -> str:
        h = self.hello
        if not h:
            return "Not connected"
        self.conn_label.setToolTip(f"Firmware {h.version}, built {h.build}")
        text = f"<b style='color:#34db9b'>Connected</b> - firmware {h.version}"
        if h.sim:
            text += " <b style='color:#f29f38'>SIMULATOR build</b>"
        if status:
            if status.running:
                text += f"  |  <b style='color:#ff4c53'>ENGINE RUNNING ({status.rpm} rpm): saving is off</b>"
            else:
                text += f"  |  ECU {'online' if status.linked else 'offline'}"
            if status.driver:
                text += f"  |  Driver: {status.driver}"
        return text

    def _poll_status(self):
        if not self.link.connected or self.busy:
            return
        try:
            st = self.link.status()
        except DashError as e:
            self._lost(e)
            return
        self.engine_running = st.running
        self.conn_label.setText(self._conn_text(st))
        self._update_buttons()

    def _lost(self, e: Exception):
        self.link.close()
        self.hello = None
        self.connect_btn.setText("Connect")
        self.conn_label.setText("Disconnected")
        self.device = {}
        self._changed()
        QMessageBox.warning(self, APP_NAME, f"Lost the connection to the dash.\n\n{e}")

    def _update_buttons(self):
        c = self.link.connected
        have = bool(self.items)
        for b in (self.read_btn, self.defaults_btn, self.clock_btn):
            b.setEnabled(c and not self.busy)
        self.export_btn.setEnabled(have)
        self.save_btn.setEnabled(c and have and not self.engine_running and not self.busy)

    # ---- actions ----
    def _run(self, fn):
        """Run a dash operation with a busy cursor; report errors."""
        self.busy = True
        self._update_buttons()
        QApplication.setOverrideCursor(Qt.WaitCursor)
        try:
            return fn()
        except DashError as e:
            if not self.link.connected:
                QApplication.restoreOverrideCursor()
                self.busy = False
                self._lost(e)
                return None
            QApplication.restoreOverrideCursor()
            QMessageBox.warning(self, APP_NAME, str(e))
            return None
        finally:
            if QApplication.overrideCursor():
                QApplication.restoreOverrideCursor()
            self.busy = False
            self._update_buttons()

    def _read(self):
        if self._has_unsaved() and QMessageBox.question(
                self, APP_NAME, "Discard your unsaved changes and read the dash again?") != QMessageBox.Yes:
            return
        items = self._run(self.link.list_items)
        if items is None:
            return
        self._apply_items(items)
        self._poll_status()

    def _apply_items(self, items: list[Item]):
        """Show what the dash sent. Rebuild the tabs if the settings or their units changed."""
        self.device = {it.key: it.value for it in items}
        shape = lambda lst: [(i.key, i.unit, i.lo, i.hi) for i in lst]   # noqa: E731
        if shape(items) != shape(self.items):
            current = self.tabs.currentIndex()
            self._build_tabs(items)
            self.tabs.setCurrentIndex(max(0, min(current, self.tabs.count() - 1)))
        self.load_values(self.device)

    def _has_unsaved(self) -> bool:
        return bool(self.items) and bool(self.device) and self.values() != self.device

    def _defaults(self):
        items = self._run(lambda: self.link.list_items(defaults=True))
        if items is None:
            return
        self.load_values({it.key: it.value for it in items})
        QMessageBox.information(self, APP_NAME, "Factory defaults loaded into the window.\n"
                                                "Nothing is changed on the dash until you press Save to dash.")

    def _save(self):
        err = self._check()
        if err:
            QMessageBox.warning(self, APP_NAME, err)
            return
        values = self.values()
        progress = QProgressDialog("Sending settings to the dash...", None, 0, len(values), self)
        progress.setWindowModality(Qt.WindowModal)
        progress.setMinimumDuration(300)

        def step(i, n):
            progress.setValue(i)
            QApplication.processEvents()

        ok = self._run(lambda: self.link.save(values, step) or True)
        progress.close()
        if not ok:
            return
        units_changed = values.get(UNITS_KEY) != self.device.get(UNITS_KEY)
        self.device = dict(values)
        if units_changed:
            # Every converted value and label changes: read them back in the new units.
            items = self._run(self.link.list_items)
            if items is not None:
                self._apply_items(items)
        self._changed()
        QMessageBox.information(self, APP_NAME,
                                "Saved. Limits, shift lights, fuel, units and controls apply right away.\n"
                                "Driver names show in the boot menu next time the dash powers on.")

    def _sync_clock(self):
        now = datetime.now()
        if self._run(lambda: self.link.set_time(now) or True):
            QMessageBox.information(self, APP_NAME, f"Dash clock set to {now:%Y-%m-%d %H:%M:%S}.")

    def _export(self):
        path, _ = QFileDialog.getSaveFileName(self, "Save settings profile",
                                              f"dash_settings_{datetime.now():%Y-%m-%d}.json",
                                              "Dash settings (*.json)")
        if not path:
            return
        data = {
            "app": APP_NAME, "format": PROFILE_FORMAT, "saved": datetime.now().isoformat(timespec="seconds"),
            "firmware": self.hello.version if self.hello else None,
            "values": self.values(),
            "items": [it.to_dict() for it in self.items],   # lets the profile be edited without a dash
        }
        with open(path, "w", encoding="utf-8") as f:
            json.dump(data, f, indent=2)

    def _import(self):
        path, _ = QFileDialog.getOpenFileName(self, "Open settings profile", "", "Dash settings (*.json)")
        if not path:
            return
        try:
            with open(path, encoding="utf-8") as f:
                data = json.load(f)
            values = {str(k): str(v) for k, v in data["values"].items()}
        except (OSError, ValueError, KeyError, AttributeError) as e:
            QMessageBox.warning(self, APP_NAME, f"Could not read that profile:\n{e}")
            return
        if not self.items:
            try:
                items = [Item(**d) for d in data.get("items", [])]
            except TypeError:
                items = []
            if not items:
                QMessageBox.warning(self, APP_NAME, "Connect to the dash first, then open the profile.")
                return
            self._build_tabs(items)
        here = self.values().get(UNITS_KEY)
        there = values.get(UNITS_KEY, "0")        # profiles from before this setting are metric
        if here is not None and here != there:
            names = {"0": "metric", "1": "US"}
            QMessageBox.warning(
                self, APP_NAME,
                f"This profile was saved in {names.get(there, there)} units, but the window is showing "
                f"{names.get(here, here)} units.\n\nOn the Display tab set Units to "
                f"{names.get(there, there)}, press Save to dash, then open the profile again.")
            return
        known = {it.key for it in self.items}
        unknown = sorted(set(values) - known)
        self.load_values({k: v for k, v in values.items() if k in known})
        note = "Profile loaded. Press Save to dash to apply it." if self.link.connected else \
            "Profile loaded for editing. Connect to a dash to apply it, or Save profile to keep your edits."
        if unknown:
            note += f"\n\n{len(unknown)} setting(s) in the file are not used by this dash and were skipped."
        QMessageBox.information(self, APP_NAME, note)

    def _dash_log(self, line: str):
        self.log.appendPlainText(f"{datetime.now():%H:%M:%S}  {line}")

    def closeEvent(self, event):
        if self._has_unsaved() and QMessageBox.question(
                self, APP_NAME, "You have unsaved changes. Quit anyway?") != QMessageBox.Yes:
            event.ignore()
            return
        self.link.close()
        event.accept()


def dark_palette(app: QApplication):
    app.setStyle("Fusion")
    p = QPalette()
    bg, panel, text = QColor("#0f1319"), QColor("#171c24"), QColor("#e8edf5")
    p.setColor(QPalette.Window, bg)
    p.setColor(QPalette.WindowText, text)
    p.setColor(QPalette.Base, panel)
    p.setColor(QPalette.AlternateBase, bg)
    p.setColor(QPalette.Text, text)
    p.setColor(QPalette.Button, QColor("#1f2630"))
    p.setColor(QPalette.ButtonText, text)
    p.setColor(QPalette.ToolTipBase, panel)
    p.setColor(QPalette.ToolTipText, text)
    p.setColor(QPalette.Highlight, QColor(ACCENT))
    p.setColor(QPalette.HighlightedText, QColor("#05070a"))
    p.setColor(QPalette.PlaceholderText, QColor("#6b7686"))
    p.setColor(QPalette.Disabled, QPalette.Text, QColor("#6b7686"))
    p.setColor(QPalette.Disabled, QPalette.ButtonText, QColor("#6b7686"))
    app.setPalette(p)
    app.setStyleSheet(f"QToolTip{{border:1px solid {ACCENT};}} "
                      f"QTabBar::tab{{padding:{ui(8)}px {ui(16)}px;}} "
                      f"QPushButton{{padding:{ui(5)}px {ui(12)}px;}} "
                      f"QCheckBox::indicator{{width:{ui(16)}px;height:{ui(16)}px;}}")


def main():
    app = QApplication(sys.argv)
    app.setApplicationName(APP_NAME)
    icon = resource("app.ico")
    if os.path.exists(icon):
        app.setWindowIcon(QIcon(icon))
    setup_scaling(app)
    dark_palette(app)
    w = MainWindow()
    w.show()
    sys.exit(app.exec())


if __name__ == "__main__":
    main()

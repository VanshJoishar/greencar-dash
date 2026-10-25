"""USB serial link to the GreenCar dash (protocol: src/settings/config_link.h)."""
from __future__ import annotations

import time
from dataclasses import dataclass, field
from datetime import datetime

import serial
import serial.tools.list_ports

ESPRESSIF_VID = 0x303A


@dataclass
class Item:
    key: str
    type: str          # I int, F float, O float or "off", B bool, S text
    lo: float
    hi: float
    value: str
    group: str
    label: str
    unit: str
    help: str

    @staticmethod
    def parse(line: str) -> "Item":
        parts = line[len("$ITEM "):].split("|", 8)
        while len(parts) < 9:
            parts.append("")
        key, typ, lo, hi, value, group, label, unit, help_ = parts
        return Item(key, typ, float(lo), float(hi), value, group, label, unit, help_)

    def to_dict(self) -> dict:
        return self.__dict__.copy()


@dataclass
class Hello:
    version: str = "?"
    build: str = "?"
    sim: bool = False


@dataclass
class Status:
    linked: bool = False
    rpm: int = 0
    running: bool = False
    driver: str = ""


class DashError(Exception):
    pass


def find_ports() -> list[tuple[str, str, bool]]:
    """(device, description, looks_like_dash) for every serial port, dash first."""
    out = []
    for p in serial.tools.list_ports.comports():
        out.append((p.device, p.description or p.device, p.vid == ESPRESSIF_VID))
    out.sort(key=lambda t: (not t[2], t[0]))
    return out


class DashLink:
    def __init__(self, log=None):
        self.ser: serial.Serial | None = None
        self.log = log or (lambda line: None)   # receives every non-protocol line

    # ---- connection ----
    def open(self, port: str, wait_s: float = 8.0, pump=None) -> Hello:
        ser = serial.Serial()
        ser.port = port
        ser.baudrate = 115200
        ser.timeout = 0.05
        ser.write_timeout = 1.0
        # Keep DTR/RTS low: on the ESP32-S3 USB port, toggling them resets the chip.
        ser.dtr = False
        ser.rts = False
        ser.open()
        self.ser = ser
        # The dash may be booting (logo is 3 s) - keep asking for a while.
        deadline = time.time() + wait_s
        while time.time() < deadline:
            if pump:
                pump()
            try:
                line = self._command("$HELLO", lambda l: l.startswith("$HELLO "), timeout=0.6)
            except DashError:
                continue
            body = line[len("$HELLO "):].split("|")
            if not body or body[0] != "GreenCarDash":
                self.close()
                raise DashError("This device is not a GreenCar dash.")
            h = Hello()
            if len(body) > 1:
                h.version = body[1]
            if len(body) > 2:
                h.build = body[2]
            h.sim = len(body) > 3 and body[3].strip() == "sim=1"
            self._drain(0.2)
            return h
        self.close()
        raise DashError("No answer from the dash. Is it running the new firmware?\n"
                        "(Flash it once from VS Code: pio run -e dash -t upload)")

    def close(self):
        if self.ser:
            try:
                self.ser.close()
            except Exception:
                pass
        self.ser = None

    @property
    def connected(self) -> bool:
        return self.ser is not None and self.ser.is_open

    # ---- low level ----
    def _drain(self, seconds: float):
        end = time.time() + seconds
        while time.time() < end:
            line = self._readline()
            if line is None:
                continue

    def _readline(self) -> str | None:
        if not self.ser:
            raise DashError("Not connected.")
        try:
            raw = self.ser.readline()
        except serial.SerialException as e:
            self.close()
            raise DashError(f"Connection lost: {e}") from e
        if not raw:
            return None
        line = raw.decode("utf-8", "replace").strip()
        if line and not line.startswith("$"):
            self.log(line)
        return line or None

    def _send(self, text: str):
        if not self.ser:
            raise DashError("Not connected.")
        try:
            self.ser.write((text + "\n").encode("utf-8"))
        except serial.SerialException as e:
            self.close()
            raise DashError(f"Connection lost: {e}") from e

    def _command(self, text: str, done, timeout: float = 2.0) -> str:
        """Send one command and return the first reply line for which done(line) is true."""
        self._send(text)
        end = time.time() + timeout
        while time.time() < end:
            line = self._readline()
            if line and done(line):
                return line
        raise DashError(f"The dash did not answer '{text.split()[0]}'.")

    # ---- protocol ----
    def status(self) -> Status:
        line = self._command("$STATUS", lambda l: l.startswith("$STATUS "), timeout=1.0)
        s = Status()
        head, _, driver = line.partition(" driver=")
        s.driver = driver
        for tok in head.split()[1:]:
            k, _, v = tok.partition("=")
            if k == "linked":
                s.linked = v == "1"
            elif k == "rpm":
                s.rpm = int(v or 0)
            elif k == "running":
                s.running = v == "1"
        return s

    def list_items(self, defaults: bool = False) -> list[Item]:
        self._send("$LISTDEFAULTS" if defaults else "$LIST")
        items: list[Item] = []
        end = time.time() + 5.0
        while time.time() < end:
            line = self._readline()
            if not line:
                continue
            if line.startswith("$ITEM "):
                items.append(Item.parse(line))
            elif line.startswith("$END"):
                return items
        raise DashError("The dash did not send its settings list.")

    def save(self, values: dict[str, str], progress=None) -> None:
        """Send every value and store them. Raises DashError with the dash's reason."""
        self._command("$BEGIN", lambda l: l == "$OK BEGIN")
        for i, (key, value) in enumerate(values.items()):
            reply = self._command(f"$SET {key} {value}",
                                  lambda l, k=key: l == f"$OK {k}" or l.startswith(f"$ERR SET {k}:"))
            if reply.startswith("$ERR"):
                raise DashError(reply[len("$ERR SET "):])
            if progress:
                progress(i + 1, len(values))
        reply = self._command("$SAVE", lambda l: l == "$OK SAVED" or l.startswith("$ERR SAVE "), timeout=4.0)
        if reply.startswith("$ERR"):
            raise DashError(reply[len("$ERR SAVE "):])

    def set_time(self, when: datetime) -> None:
        reply = self._command("$TIME " + when.strftime("%Y-%m-%d %H:%M:%S"),
                              lambda l: l == "$OK TIME" or l.startswith("$ERR clock") or l.startswith("$ERR time"))
        if reply.startswith("$ERR"):
            raise DashError(reply[5:])

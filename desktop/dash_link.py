"""Link to the GreenCar dash over USB serial or the dash's Wi-Fi (protocol: src/settings/config_link.h)."""
from __future__ import annotations

import hashlib
import socket
import time
from dataclasses import dataclass, field
from datetime import datetime

import serial
import serial.tools.list_ports

ESPRESSIF_VID = 0x303A

# Wi-Fi settings link (src/config.h: WIFI_SSID, WIFI_PASSWORD, WIFI_TCP_PORT).
WIFI_PORT = "wifi"            # pseudo port name used in the port list
WIFI_SSID = "GreenCar-Dash"
WIFI_PASSWORD = "GreenCar-Dash"
WIFI_HOST = "192.168.4.1"
WIFI_TCP_PORT = 3333
WIFI_HELP = (
    "Could not reach the dash over Wi-Fi.\n\n"
    "1. On the dash (engine off): tap the button 3 times quickly, then hold it, to open the "
    "driver menu. Pick WI-FI, then TURN ON.\n"
    f"2. On this laptop, join the Wi-Fi network {WIFI_SSID} (password {WIFI_PASSWORD}).\n"
    "3. Press Connect again.")

APP_SLOT_BYTES = 0x640000     # partitions: each firmware slot is 6.25 MB
ESP32S3_CHIP_ID = 9


@dataclass
class Item:
    key: str
    type: str          # I int, F float, O float or "off", B bool, S text, C choice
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


class TcpPort:
    """Duck-types the parts of serial.Serial that DashLink uses, over the dash's Wi-Fi."""

    def __init__(self, host: str, port: int, timeout: float = 4.0):
        self.sock = socket.create_connection((host, port), timeout=timeout)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.sock.settimeout(0.05)
        self.buf = b""
        self.is_open = True

    def readline(self) -> bytes:
        while b"\n" not in self.buf:
            try:
                chunk = self.sock.recv(4096)
            except socket.timeout:
                return b""                    # nothing complete yet, like a serial timeout
            if not chunk:
                self.close()
                raise OSError("the dash closed the connection")
            self.buf += chunk
        line, _, self.buf = self.buf.partition(b"\n")
        return line + b"\n"

    def write(self, data: bytes) -> int:
        self.sock.settimeout(15)
        try:
            self.sock.sendall(data)
        finally:
            self.sock.settimeout(0.05)
        return len(data)

    def close(self):
        self.is_open = False
        try:
            self.sock.close()
        except OSError:
            pass


def check_firmware(data: bytes) -> None:
    """Raise DashError unless data is a GreenCar firmware update (firmware.bin, not the full image)."""
    if len(data) < 0x1000 or data[0] != 0xE9:
        raise DashError("This is not an ESP32 firmware file.")
    if len(data) > 0x10000 and data[0x8000:0x8002] == b"\xaa\x50":
        raise DashError("This is the full image for a new board (flashed at 0x0 over USB).\n\n"
                        "Pick the update file instead: dash-...-update-0x10000.bin from the release, "
                        "or .pio/build/dash_v3/firmware.bin.")
    if int.from_bytes(data[12:14], "little") != ESP32S3_CHIP_ID:
        raise DashError("This firmware is not for an ESP32-S3.")
    if b"GreenCarDash" not in data:
        raise DashError("This is not GreenCar dash firmware.")
    if len(data) > APP_SLOT_BYTES:
        raise DashError("This firmware is too big for the dash.")


class DashLink:
    def __init__(self, log=None):
        self.ser: serial.Serial | TcpPort | None = None
        self.over_wifi = False
        self.log = log or (lambda line: None)   # receives every non-protocol line

    # ---- connection ----
    def open(self, port: str, wait_s: float = 8.0, pump=None) -> Hello:
        self.over_wifi = port == WIFI_PORT
        if self.over_wifi:
            try:
                self.ser = TcpPort(WIFI_HOST, WIFI_TCP_PORT)
            except OSError as e:
                raise DashError(WIFI_HELP) from e
        else:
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
                if not self.ser:
                    raise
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
                        "(Flash it once from VS Code: cd dash_v3, pio run -e dash_v3 -t upload)")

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
        except (serial.SerialException, OSError) as e:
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
        except (serial.SerialException, OSError) as e:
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

    def update_firmware(self, path: str, progress=None) -> None:
        """Send firmware.bin over Wi-Fi. The dash checks it, installs it and restarts;
        settings are kept. Closes the link afterwards. Raises DashError on failure."""
        if not self.over_wifi:
            raise DashError("Firmware updates work over Wi-Fi only. Connect with the Wi-Fi option.")
        with open(path, "rb") as f:
            data = f.read()
        check_firmware(data)
        reply = self._command(f"$OTA {len(data)} {hashlib.md5(data).hexdigest()}",
                              lambda l: l.startswith("$OK OTA") or l.startswith("$ERR"), timeout=10.0)
        if reply != "$OK OTA READY":
            raise DashError("The dash refused the update: " + reply.split(" ", 2)[-1])
        chunk = 8192
        for i in range(0, len(data), chunk):
            try:
                self.ser.write(data[i:i + chunk])
            except OSError as e:
                self.close()
                raise DashError(f"Connection lost during the update: {e}\n\n"
                                "The dash keeps its old firmware. Try again.") from e
            if progress:
                progress(min(i + chunk, len(data)), len(data))
        end = time.time() + 60
        while time.time() < end:
            line = self._readline()
            if line == "$OK OTA DONE":
                self.close()
                return
            if line and line.startswith("$ERR"):
                raise DashError("The update failed: " + line.split(" ", 2)[-1] +
                                "\n\nThe dash keeps its old firmware.")
        raise DashError("The dash did not confirm the update.")

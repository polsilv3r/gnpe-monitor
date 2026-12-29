#!/usr/bin/env python3
"""GNPE Monitor - usluga JSON na HP.

Zbiera dane o HP (uptime, CPU, RAM, dysk C:), pinguje router Flint 2
i internet, sledzi alarmy wraz z czasem ich rozpoczecia i wystawia
wynik jako JSON dla dongle'a GNPE:

    http://192.168.8.112:8765/status.json

Tylko biblioteka standardowa Pythona (bez psutil). Dane routera (uptime, klienci, predkosc WAN) pobierane sa przez SSH
kluczem HP ograniczonym na routerze opcja command= do jednego polecenia
tylko-do-odczytu (cat /proc/uptime, listy skojarzen WiFi iwinfo
rax0/ra0, liczniki interfejsu eth1). Liczba klientow to liczba
stacji skojarzonych z WiFi (bez klientow przewodowych).
"""

import ctypes
import json
import os
import re
import shutil
import subprocess
import threading
import urllib.request
import time
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

HOST = "0.0.0.0"
PORT = 8765
FLINT_IP = "192.168.8.1"
INTERNET_HOST = "1.1.1.1"
T490_URL = "http://192.168.8.161:8766/"

RAM_ALARM_GB = 0.5
DISK_ALARM_GB = 10.0

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
LOG_PATH = os.path.join(BASE_DIR, "gnpe-monitor.log")
LOG_MAX_BYTES = 256 * 1024

lock = threading.Lock()
state = {
    "czas": "--:--",
    "hp_online": 1,
    "hp_uptime_d": -1,
    "hp_cpu": -1,
    "hp_ram_free_gb": -1,
    "hp_ram_total_gb": -1,
    "hp_disk_free_gb": -1,
    "flint_online": 0,
    "flint_ping_ms": -1,
    "internet_online": 0,
    "internet_ping_ms": -1,
    "flint_uptime_d": -1,
    "flint_clients": -1,
    "wan_down": -1,
    "wan_up": -1,
    "t490_online": 0,
    "t490_uptime_d": -1,
    "t490_cpu": -1,
    "t490_ram_free_gb": -1,
    "t490_ram_total_gb": -1,
    "t490_disk_free_gb": -1,
    "t490_disk2_letter": "",
    "t490_disk2_free_gb": -1,
    "t490_battery_pct": -1,
    "t490_battery_charging": 0,
    "alarm": 0,
    "alarm_text": "",
    "alarm_since": "",
}
alarm_since_map = {}
_ram_alarm_on = False   # histereza: wlacz <0,5 GB, wylacz >0,7 GB
_disk_alarm_on = False  # histereza: wlacz <10 GB, wylacz >11 GB
_prev_wan = None  # (czas, rx_bytes, tx_bytes) interfejsu eth1


def log(message):
    line = "%s %s\n" % (datetime.now().strftime("%Y-%m-%d %H:%M:%S"), message)
    try:
        if os.path.exists(LOG_PATH) and os.path.getsize(LOG_PATH) > LOG_MAX_BYTES:
            with open(LOG_PATH, "r", encoding="utf-8", errors="ignore") as fh:
                tail = fh.readlines()[-200:]
            with open(LOG_PATH, "w", encoding="utf-8") as fh:
                fh.writelines(tail)
        with open(LOG_PATH, "a", encoding="utf-8") as fh:
            fh.write(line)
    except OSError:
        pass


# --- metryki HP przez WinAPI (ctypes) -------------------------------------

class MEMORYSTATUSEX(ctypes.Structure):
    _fields_ = [
        ("dwLength", ctypes.c_ulong),
        ("dwMemoryLoad", ctypes.c_ulong),
        ("ullTotalPhys", ctypes.c_ulonglong),
        ("ullAvailPhys", ctypes.c_ulonglong),
        ("ullTotalPageFile", ctypes.c_ulonglong),
        ("ullAvailPageFile", ctypes.c_ulonglong),
        ("ullTotalVirtual", ctypes.c_ulonglong),
        ("ullAvailVirtual", ctypes.c_ulonglong),
        ("ullAvailExtendedVirtual", ctypes.c_ulonglong),
    ]


class FILETIME(ctypes.Structure):
    _fields_ = [("dwLowDateTime", ctypes.c_ulong), ("dwHighDateTime", ctypes.c_ulong)]

    def value(self):
        return (self.dwHighDateTime << 32) | self.dwLowDateTime


kernel32 = ctypes.windll.kernel32


def ram_gb():
    status = MEMORYSTATUSEX()
    status.dwLength = ctypes.sizeof(MEMORYSTATUSEX)
    if not kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
        return -1, -1
    gib = 1024 ** 3
    return round(status.ullAvailPhys / gib, 1), round(status.ullTotalPhys / gib, 1)


def uptime_days():
    ms = kernel32.GetTickCount64()
    return int(ms // 86400000)


_prev_cpu = None


def cpu_percent():
    global _prev_cpu
    idle, kernel, user = FILETIME(), FILETIME(), FILETIME()
    if not kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel),
                                    ctypes.byref(user)):
        return -1
    current = (idle.value(), kernel.value() + user.value())
    if _prev_cpu is None:
        _prev_cpu = current
        return -1
    idle_delta = current[0] - _prev_cpu[0]
    total_delta = current[1] - _prev_cpu[1]
    _prev_cpu = current
    if total_delta <= 0:
        return -1
    percent = 100.0 * (1.0 - idle_delta / total_delta)
    return max(0, min(100, int(round(percent))))


def disk_free_gb():
    try:
        return int(shutil.disk_usage("C:\\").free // (1024 ** 3))
    except OSError:
        return -1


def ping_ms(host):
    try:
        result = subprocess.run(
            ["ping", "-n", "1", "-w", "1000", host],
            capture_output=True, text=True, timeout=5,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
    except (OSError, subprocess.TimeoutExpired):
        return -1
    if result.returncode != 0 or "TTL=" not in result.stdout.upper():
        return -1
    match = re.search(r"[=<]\s*(\d+)\s*ms", result.stdout)
    return int(match.group(1)) if match else 0


def flint_status():
    """Odczyt statusu Flinta przez SSH kluczem ograniczonym command=.

    Zwraca dict z polami flint_uptime_d/flint_clients/wan_down/wan_up
    albo None, gdy odczyt sie nie powiedzie. Predkosc WAN liczona
    z roznicy licznikow eth1 miedzy kolejnymi odczytami.
    """
    global _prev_wan
    key = os.path.join(BASE_DIR, "id_ed25519_gnpe")
    known_hosts = os.path.join(BASE_DIR, "known_hosts_flint")
    ssh = r"C:\Windows\System32\OpenSSH\ssh.exe"
    if not os.path.exists(ssh):
        ssh = "ssh"
    try:
        result = subprocess.run(
            [ssh, "-i", key, "-o", "IdentitiesOnly=yes", "-o", "BatchMode=yes",
             "-o", "StrictHostKeyChecking=accept-new",
             "-o", "UserKnownHostsFile=" + known_hosts,
             "-o", "ConnectTimeout=4", "-T", "root@" + FLINT_IP, "status"],
            capture_output=True, text=True, timeout=8,
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
    except (OSError, subprocess.TimeoutExpired):
        return None
    if result.returncode != 0:
        return None
    lines = [ln.strip() for ln in result.stdout.splitlines() if ln.strip()]
    try:
        uptime_s = float(lines[0].split()[0])
        clients = sum(1 for ln in lines
                      if re.match(r"^[0-9A-Fa-f]{2}(:[0-9A-Fa-f]{2}){5}\b", ln))
        wan_line = next(ln for ln in lines if ln.startswith("eth1:"))
        fields = wan_line.split(":", 1)[1].split()
        rx_bytes, tx_bytes = int(fields[0]), int(fields[8])
    except (IndexError, ValueError, StopIteration):
        return None
    now = time.time()
    wan_down = wan_up = -1
    if _prev_wan is not None:
        dt = now - _prev_wan[0]
        if dt > 0 and rx_bytes >= _prev_wan[1] and tx_bytes >= _prev_wan[2]:
            wan_down = round((rx_bytes - _prev_wan[1]) * 8 / dt / 1e6, 1)
            wan_up = round((tx_bytes - _prev_wan[2]) * 8 / dt / 1e6, 1)
    _prev_wan = (now, rx_bytes, tx_bytes)
    return {
        "flint_uptime_d": int(uptime_s // 86400),
        "flint_clients": clients,
        "wan_down": wan_down,
        "wan_up": wan_up,
    }



def t490_status():
    """Odczyt agenta T490 (JSON na porcie 8766) albo None."""
    try:
        with urllib.request.urlopen(T490_URL, timeout=4) as resp:
            data = json.loads(resp.read().decode("utf-8"))
    except Exception:
        return None
    try:
        return {
            "t490_online": 1,
            "t490_uptime_d": int(data["uptime_s"] // 86400),
            "t490_cpu": int(data["cpu_pct"]),
            "t490_ram_free_gb": round(float(data["ram_free_gb"]), 1),
            "t490_ram_total_gb": round(float(data["ram_total_gb"]), 1),
            "t490_disk_free_gb": round(float(data["disk_free_gb"]), 1),
            "t490_disk2_letter": str(data.get("disk2_letter") or ""),
            "t490_disk2_free_gb": round(float(data["disk2_free_gb"]), 1) if data.get("disk2_free_gb") is not None else -1,
            "t490_battery_pct": int(data["battery_pct"]) if data.get("battery_pct") is not None else -1,
            "t490_battery_charging": 1 if data.get("battery_charging") else 0,
        }
    except (KeyError, TypeError, ValueError):
        return None

# --- alarmy ----------------------------------------------------------------

def evaluate_alarms(snapshot):
    """Zwraca (tekst_alarmu, od_kiedy) dla najwazniejszego aktywnego alarmu."""
    now = datetime.now().strftime("%H:%M")
    global _ram_alarm_on, _disk_alarm_on
    if 0 <= snapshot["hp_ram_free_gb"] < RAM_ALARM_GB:
        _ram_alarm_on = True
    elif snapshot["hp_ram_free_gb"] > RAM_ALARM_GB + 0.2:
        _ram_alarm_on = False
    if 0 <= snapshot["hp_disk_free_gb"] < DISK_ALARM_GB:
        _disk_alarm_on = True
    elif snapshot["hp_disk_free_gb"] > DISK_ALARM_GB + 1:
        _disk_alarm_on = False
    active = []  # (klucz, tekst) - klucz stabilny, tekst moze miec wartosc
    if not snapshot["flint_online"]:
        active.append(("flint", "Flint 2 OFFLINE"))
    if not snapshot["internet_online"]:
        active.append(("internet", "Brak internetu"))
    if _ram_alarm_on:
        active.append(("ram", "HP: malo RAM %.1f GB" % snapshot["hp_ram_free_gb"]))
    if _disk_alarm_on:
        active.append(("dysk", "HP: malo dysku C: %d GB" % snapshot["hp_disk_free_gb"]))

    keys = [key for key, _ in active]
    for key in list(alarm_since_map):
        if key not in keys:
            del alarm_since_map[key]
    for key, _ in active:
        alarm_since_map.setdefault(key, now)

    if not active:
        return "", ""
    key, text = active[0]
    return text, alarm_since_map[key]


# --- petla probkowania ------------------------------------------------------

def sampler():
    last_ping = 0.0
    while True:
        try:
            free_ram, total_ram = ram_gb()
            snapshot = {
                "czas": datetime.now().strftime("%H:%M"),
                "hp_online": 1,
                "hp_uptime_d": uptime_days(),
                "hp_cpu": cpu_percent(),
                "hp_ram_free_gb": free_ram,
                "hp_ram_total_gb": total_ram,
                "hp_disk_free_gb": disk_free_gb(),
            }
            now = time.time()
            if now - last_ping >= 10 or last_ping == 0:
                last_ping = now
                flint_ping = ping_ms(FLINT_IP)
                internet_ping = ping_ms(INTERNET_HOST)
                snapshot.update({
                    "flint_online": 1 if flint_ping >= 0 else 0,
                    "flint_ping_ms": flint_ping,
                    "internet_online": 1 if internet_ping >= 0 else 0,
                    "internet_ping_ms": internet_ping,
                })
                flint = flint_status()
                if flint is not None:
                    snapshot.update(flint)
                    snapshot["flint_online"] = 1
                t490 = t490_status()
                if t490 is not None:
                    snapshot.update(t490)
                else:
                    snapshot["t490_online"] = 0
            with lock:
                state.update(snapshot)
                alarm_text, alarm_since = evaluate_alarms(state)
                state["alarm"] = 1 if alarm_text else 0
                state["alarm_text"] = alarm_text
                state["alarm_since"] = alarm_since
        except Exception as exc:  # usluga ma dzialac dalej mimo bledu probki
            log("blad probkowania: %r" % (exc,))
        time.sleep(2)


# --- HTTP -------------------------------------------------------------------

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/status.json":
            with lock:
                payload = json.dumps(state).encode("utf-8")
            log("GET /status.json z %s" % (self.client_address[0],))
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)
        elif self.path == "/":
            body = b"GNPE Monitor JSON: /status.json\n"
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        else:
            self.send_response(404)
            self.end_headers()

    def log_message(self, fmt, *args):
        pass  # wlasny log w pliku, bez stderr


def main():
    threading.Thread(target=sampler, daemon=True).start()
    server = ThreadingHTTPServer((HOST, PORT), Handler)
    log("start uslugi na porcie %d" % PORT)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()

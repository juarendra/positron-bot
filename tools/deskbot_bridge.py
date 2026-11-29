#!/usr/bin/env python3
"""Send PC telemetry and optional desk data to DeskBot.

The bridge intentionally does not invent integrations for AI, room sensors, or
music. Put those values in ``--extra-json`` and the bridge forwards them.

Example extra JSON::

    {
      "ai": {"status": "RUNNING", "used": 42, "limit": 100},
      "room": {"temperature": 25.4, "humidity": 61, "aqi": 18},
      "home": {"status": "DESK LIGHT ON"},
      "music": {"title": "Focus Mix", "artist": "DeskBot"},
      "notification": {"title": "BUILD", "message": "Done", "ttl": 30}
    }
"""

from __future__ import annotations

import argparse
import json
import os
import platform
import shutil
import subprocess
import time
from pathlib import Path
from typing import Any
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen


WINDOWS_METRICS = r"""
$cpu = (Get-CimInstance Win32_Processor | Measure-Object -Property LoadPercentage -Average).Average
$os = Get-CimInstance Win32_OperatingSystem
$total = [double]$os.TotalVisibleMemorySize
$free = [double]$os.FreePhysicalMemory
$used = if ($total -gt 0) { (($total - $free) / $total) * 100 } else { 0 }
[pscustomobject]@{
  cpu_percent = [math]::Round([double]$cpu, 1)
  memory_percent = [math]::Round($used, 1)
} | ConvertTo-Json -Compress
""".strip()


WINDOWS_GPU_METRICS = r"""
$gpu = 0
try {
  $samples = @(Get-Counter '\GPU Engine(*)\Utilization Percentage' -ErrorAction Stop).CounterSamples |
    Where-Object { $_.InstanceName -match 'engtype_3D' } |
    ForEach-Object { [double]$_.CookedValue }
  if ($samples.Count -gt 0) {
    $gpu = ($samples | Measure-Object -Average).Average
  }
} catch {}
[math]::Round([double]$gpu, 1) | ConvertTo-Json
""".strip()


def windows_pc_metrics() -> dict[str, Any]:
    result = subprocess.run(
        ["powershell", "-NoProfile", "-NonInteractive", "-Command", WINDOWS_METRICS],
        capture_output=True,
        text=True,
        timeout=5,
        check=True,
    )
    data = json.loads(result.stdout)
    gpu = 0.0
    try:
        gpu_result = subprocess.run(
            ["powershell", "-NoProfile", "-NonInteractive", "-Command", WINDOWS_GPU_METRICS],
            capture_output=True,
            text=True,
            timeout=3,
            check=True,
        )
        gpu = float(json.loads(gpu_result.stdout))
    except (OSError, subprocess.SubprocessError, ValueError, json.JSONDecodeError):
        pass
    return {
        "cpu_percent": float(data.get("cpu_percent", 0)),
        "memory_percent": float(data.get("memory_percent", 0)),
        "gpu_percent": gpu,
    }


def unix_gpu_percent() -> float:
    if not shutil.which("nvidia-smi"):
        return 0.0
    try:
        result = subprocess.run(
            ["nvidia-smi", "--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"],
            capture_output=True,
            text=True,
            timeout=5,
            check=True,
        )
        values = [float(line.strip()) for line in result.stdout.splitlines() if line.strip()]
        return round(sum(values) / len(values), 1) if values else 0.0
    except (OSError, subprocess.SubprocessError, ValueError):
        return 0.0


def proc_memory_percent() -> float:
    values: dict[str, float] = {}
    try:
        for line in Path("/proc/meminfo").read_text(encoding="ascii").splitlines():
            name, raw = line.split(":", 1)
            values[name] = float(raw.strip().split()[0])
    except (FileNotFoundError, OSError, ValueError):
        return 0.0
    total = values.get("MemTotal", 0)
    available = values.get("MemAvailable", values.get("MemFree", 0))
    return round((1 - available / total) * 100, 1) if total else 0.0


def unix_pc_metrics() -> dict[str, Any]:
    load = os.getloadavg()[0] if hasattr(os, "getloadavg") else 0.0
    cpu_count = os.cpu_count() or 1
    return {
        "cpu_percent": round(min(100.0, load * 100 / cpu_count), 1),
        "memory_percent": proc_memory_percent(),
        "gpu_percent": unix_gpu_percent(),
    }


def collect_pc_metrics() -> dict[str, Any]:
    system = platform.system().lower()
    try:
        metrics = windows_pc_metrics() if system == "windows" else unix_pc_metrics()
    except (OSError, subprocess.SubprocessError, ValueError, json.JSONDecodeError) as exc:
        print(f"PC metrics unavailable: {exc}")
        metrics = {}
    metrics["platform"] = system
    return metrics


def load_extra(path: str | None) -> dict[str, Any]:
    if not path:
        return {}
    data = json.loads(Path(path).read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise ValueError("extra JSON root must be an object")
    return data


def build_payload(extra_path: str | None) -> dict[str, Any]:
    payload: dict[str, Any] = {"pc": collect_pc_metrics()}
    extra = load_extra(extra_path)
    for key, value in extra.items():
        if key == "pc" and isinstance(value, dict):
            payload["pc"].update(value)
        else:
            payload[key] = value
    return payload


def send_payload(device: str, path: str, token: str | None, payload: dict[str, Any]) -> None:
    url = device.rstrip("/") + "/api/" + path
    headers = {"Content-Type": "application/json", "Accept": "application/json"}
    if token:
        headers["X-DeskBot-Token"] = token
    request = Request(
        url,
        data=json.dumps(payload, separators=(",", ":")).encode("utf-8"),
        headers=headers,
        method="POST",
    )
    with urlopen(request, timeout=5) as response:
        response.read()
        if response.status >= 300:
            raise RuntimeError(f"DeskBot returned HTTP {response.status}")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Send PC and optional telemetry to an ESP32 DeskBot.")
    parser.add_argument("--device", required=True, help="DeskBot base URL, for example http://192.168.1.4")
    parser.add_argument("--interval", type=float, default=10.0, help="Seconds between posts (default: 10)")
    parser.add_argument("--token", default=os.getenv("DESKBOT_BRIDGE_TOKEN"), help="Bridge token or DESKBOT_BRIDGE_TOKEN")
    parser.add_argument("--extra-json", help="JSON file with ai/room/home/music/task/notification data")
    parser.add_argument("--path", choices=("telemetry", "notify"), default="telemetry", help="API path (default: telemetry)")
    parser.add_argument("--once", action="store_true", help="Post once and exit")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.interval <= 0:
        raise SystemExit("--interval must be greater than zero")

    while True:
        try:
            payload = build_payload(args.extra_json)
            send_payload(args.device, args.path, args.token, payload)
            pc = payload.get("pc", {})
            print(
                f"DeskBot OK: CPU {pc.get('cpu_percent', '--')}% "
                f"RAM {pc.get('memory_percent', '--')}% "
                f"GPU {pc.get('gpu_percent', '--')}%"
            )
        except (HTTPError, URLError, OSError, ValueError, RuntimeError) as exc:
            print(f"DeskBot update failed: {exc}")
        if args.once:
            return 0
        try:
            time.sleep(args.interval)
        except KeyboardInterrupt:
            print("Stopped.")
            return 0


if __name__ == "__main__":
    raise SystemExit(main())

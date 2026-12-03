#!/usr/bin/python3
"""Headless smoke tests for the Power Guard tray settings UI."""

import importlib.util
from pathlib import Path
from types import SimpleNamespace

from PyQt6.QtCore import QSettings
from PyQt6.QtWidgets import QApplication

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location(
    "power_guard_gui", ROOT / "src/gui/power-guard-gui"
)
module = importlib.util.module_from_spec(spec)
assert spec.loader is not None
spec.loader.exec_module(module)

assert module.SOURCE_RE.fullmatch(
    "/sys/class/power_supply/AC/online"
)
assert module.SOURCE_RE.fullmatch(
    "/sys/class/power_supply/ucsi-source-psy-USBC000:002/online"
)
assert not module.SOURCE_RE.fullmatch("/etc/passwd")
assert not module.SOURCE_RE.fullmatch(
    "/sys/class/power_supply/AC/online;touch /tmp/pwned"
)

app = QApplication([])
settings = QSettings("PowerGuardTests", "PowerGuardTests")
fake_tray = SimpleNamespace(settings=settings)
dialog = module.SettingsDialog(fake_tray)
assert dialog.source.count() >= 1
assert dialog.custom_path.text().startswith("/sys/class/power_supply/")
dialog.close()
print("GUI smoke tests passed.")

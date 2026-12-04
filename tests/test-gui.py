#!/usr/bin/python3
"""Headless smoke tests for the Power Guard tray settings UI."""

import importlib.util
from importlib.machinery import SourceFileLoader
from pathlib import Path
from types import SimpleNamespace

from PyQt6.QtCore import QSettings
from PyQt6.QtWidgets import QApplication

ROOT = Path(__file__).resolve().parents[1]
loader = SourceFileLoader(
    "power_guard_gui", str(ROOT / "src/gui/power-guard-gui")
)
spec = importlib.util.spec_from_loader(loader.name, loader)
module = importlib.util.module_from_spec(spec)
loader.exec_module(module)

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

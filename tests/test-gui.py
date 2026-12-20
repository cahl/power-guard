#!/usr/bin/python3
"""Headless smoke tests for the Power Guard tray settings UI."""

import importlib.util
import tempfile
from unittest.mock import patch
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

assert module.protection_icon_state("active", True, True) == "active"
assert module.protection_icon_state("active", True, False) == "partial"
assert module.protection_icon_state("active", False, True) == "partial"
assert module.protection_icon_state("active", False, False) == "stopped"
assert module.protection_icon_state("inactive", True, True) == "stopped"
assert module.protection_icon_state("failed", True, False) == "stopped"
assert module.protection_icon_state(None, True, True) == "unknown"
assert module.protection_icon_state("activating", True, True) == "unknown"
assert module.status_text_color("Armed") == "#2eaa5b"
assert module.status_text_color("Disarmed") == "#d64545"
assert module.status_text_color("Disabled") == "#d64545"
assert module.status_text_color("Not active") == "#d64545"
assert module.status_text_color("Unavailable") == "#858b93"
assert module.status_text_color("Unknown") == "#858b93"
assert module.status_text_color("partial") == "#e0a526"


with patch.object(module.subprocess, "run") as logger:
    module.log_trigger_setting_changes(False, True, True, False)
    logged = [call.args[0][-1] for call in logger.call_args_list]
    assert logged == [
        "Power-source protection enabled",
        "Lid-close protection disabled",
    ]

with patch.object(module.subprocess, "run") as logger:
    module.log_trigger_setting_changes(True, False, True, False)
    logger.assert_not_called()

app = QApplication([])

# QWidgetAction must create its label through Qt's widget lifecycle, while
# retaining status updates made before the tray menu is first opened.
status_menu = module.QMenu()
status_action = module.make_status_action(status_menu, "Power-source trigger")
status_action.set_status("Armed")
status_widget = status_action.createWidget(status_menu)
assert isinstance(status_widget, module.QLabel)
assert status_widget.text() == "Power-source trigger: Armed"
assert "#2eaa5b" in status_widget.styleSheet()
status_action.set_status("Disabled")
assert status_widget.text() == "Power-source trigger: Disabled"
assert "#d64545" in status_widget.styleSheet()
status_action.set_status("Unavailable")
assert "#858b93" in status_widget.styleSheet()
status_action.set_status("Partial protection", "partial")
assert "#e0a526" in status_widget.styleSheet()
status_action.deleteWidget(status_widget)
status_action.set_status("Armed")
recreated_widget = status_action.createWidget(status_menu)
assert recreated_widget.text() == "Power-source trigger: Armed"
assert "#2eaa5b" in recreated_widget.styleSheet()

window = module.CountdownWindow()
window.update_remaining(87)
assert window.remaining_label.text() == "01:27"
window.clear_countdown()
settings = QSettings("PowerGuardTests", "PowerGuardTests")
settings.remove("countdown_display")
settings.remove("show_countdown_window")
fake_tray = SimpleNamespace(settings=settings)

with tempfile.TemporaryDirectory() as temp_dir:
    config = Path(temp_dir) / "power-guard.conf"
    module.CONFIG = config
    config.write_text(
        'POWER_GUARD_POWER_STATUS_FILE="/sys/class/power_supply/AC/online"\n'
        "POWER_GUARD_POWER_SOURCE_ENABLED=false\n"
        "POWER_GUARD_LID_ENABLED=true\n",
        encoding="utf-8",
    )
    assert module.configured_trigger_settings() == (False, True)
    dialog = module.SettingsDialog(fake_tray)
    assert dialog.power_source_enabled.isChecked() is False
    assert dialog.lid_enabled.isChecked() is True
    assert dialog.source.count() >= 1
    assert dialog.custom_path.text().startswith("/sys/class/power_supply/")
    assert dialog.show_countdown.isChecked() is False
    dialog.close()

    config.write_text("", encoding="utf-8")
    assert module.configured_trigger_settings() == (True, True)
print("GUI smoke tests passed.")

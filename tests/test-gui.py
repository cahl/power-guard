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

assert module.protection_icon_state("active", "ARMED", "ARMED") == "active"
assert module.protection_icon_state("active", "DISARMED", "ARMED") == "partial"
assert module.protection_icon_state("active", "ARMED", "DISABLED") == "partial"
assert module.protection_icon_state("active", "DISABLED", "ARMED") == "partial"
assert module.protection_icon_state("active", "ARMED", "UNAVAILABLE") == "partial"
assert module.protection_icon_state("active", "DISARMED", "DISARMED") == "stopped"
assert module.protection_icon_state("active", "DISABLED", "DISABLED") == "stopped"
assert module.protection_icon_state("inactive", "ARMED", "ARMED") == "stopped"
assert module.protection_icon_state("failed", "ARMED", "DISABLED") == "stopped"
assert module.protection_icon_state(None, "ARMED", "ARMED") == "unknown"
assert module.protection_icon_state("activating", "ARMED", "ARMED") == "unknown"
assert module.protection_icon_state("active", None, "ARMED") == "unknown"
assert module.protection_icon_state("active", "ARMED", "UNKNOWN") == "unknown"

assert module.inactive_trigger_status() == {
    "ac": "Not active",
    "lid": "Not active",
}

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

with patch.dict(module.os.environ, {"POWER_GUARD_VERSION": "0.1.18-test"}):
    assert module.application_version() == "0.1.18-test"

assert module.status_indicator_color("Armed") == "#2eaa5b"
assert module.status_indicator_color("Running") == "#2eaa5b"
assert module.status_indicator_color("partial") == "#e0a526"
assert module.status_indicator_color("Disarmed") == "#d64545"
assert module.status_indicator_color("Disabled") == "#d64545"
assert module.status_indicator_color("Not active") == "#d64545"
assert module.status_indicator_color("Stopped") == "#d64545"
assert module.status_indicator_color("Unavailable") == "#858b93"
assert module.status_indicator_color("Unknown") == "#858b93"
for status in ("Armed", "partial", "Disabled", "Unavailable"):
    assert not module.make_status_indicator_icon(status).isNull()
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
    assert module.inactive_trigger_status() == {
        "ac": "Disabled",
        "lid": "Not active",
    }
    config.write_text(
        "POWER_GUARD_POWER_SOURCE_ENABLED=true\n"
        "POWER_GUARD_LID_ENABLED=false\n",
        encoding="utf-8",
    )
    assert module.inactive_trigger_status() == {
        "ac": "Not active",
        "lid": "Disabled",
    }
    config.write_text(
        "POWER_GUARD_POWER_SOURCE_ENABLED=false\n"
        "POWER_GUARD_LID_ENABLED=false\n",
        encoding="utf-8",
    )
    assert module.inactive_trigger_status() == {
        "ac": "Disabled",
        "lid": "Disabled",
    }
    config.write_text(
        "POWER_GUARD_POWER_SOURCE_ENABLED=false\n"
        "POWER_GUARD_LID_ENABLED=true\n",
        encoding="utf-8",
    )
    with patch.dict(module.os.environ, {"POWER_GUARD_VERSION": "0.1.18-test"}):
        dialog = module.SettingsDialog(fake_tray)
    assert dialog.version_label.text() == "Power Guard version 0.1.18-test"
    assert dialog.power_source_enabled.isChecked() is False
    assert dialog.lid_enabled.isChecked() is True
    assert dialog.source.count() >= 1
    assert dialog.custom_path.text().startswith("/sys/class/power_supply/")
    assert dialog.show_countdown.isChecked() is False
    dialog.close()

    config.write_text("", encoding="utf-8")
    assert module.configured_trigger_settings() == (True, True)
print("GUI smoke tests passed.")

#!/usr/bin/python3
"""Validate the installed PolicyKit action's executable binding and defaults."""

import xml.etree.ElementTree as ET
from pathlib import Path

policy = Path(__file__).resolve().parents[1] / "polkit/org.powerguard.policy"
root = ET.parse(policy).getroot()
action = root.find("./action[@id='org.powerguard.manage']")
assert action is not None

expected_path = "/usr/libexec/power-guard/systemctl-helper"
annotations = {
    item.attrib.get("key"): item.text
    for item in action.findall("annotate")
}
assert annotations.get("org.freedesktop.policykit.exec.path") == expected_path

defaults = action.find("defaults")
assert defaults is not None
assert defaults.findtext("allow_any") == "no"
assert defaults.findtext("allow_inactive") == "auth_admin"
assert defaults.findtext("allow_active") == "auth_admin"

print("PolicyKit action validation passed.")

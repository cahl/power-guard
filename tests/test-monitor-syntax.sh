#!/bin/bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
bash -n "$root/src/monitor/power-guard-monitor"
bash -n "$root/src/cli/power-guard"
bash -n "$root/src/privileged/systemctl-helper"
python3 -m py_compile "$root/src/gui/power-guard-gui"
bash -n "$root/ac-disconnect-shutdown.sh"
echo "Shell syntax checks passed."

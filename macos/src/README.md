# macOS source

## Protection engine

- agent/power_guard_agent.c: root protection engine, IOKit power/lid monitoring, dynamic USB-C controller polling, grace timer, signal reload, and orderly shutdown.
- agent/power_guard_usb_ports.c/.h: discovers available USB-C power controllers from AppleSmartBattery and reads selected-controller power state.
- agent/power_guard_xpc_server.c: narrow XPC status/settings endpoint, hosted inside the root LaunchDaemon.
- agent/power_guard_control.c: unprivileged command-line XPC client used by the GUI.
- app/PowerGuardApp.swift: native SwiftUI menu-bar-only interface.

## Build components

    bash macos/src/build-agent.sh
    bash macos/src/build-control.sh
    bash macos/src/build-app.sh

The installer builder runs all three automatically. Build and runtime requirements are documented in the parent macos/README.md and macos/packaging/README.md.

The XPC endpoint is intentionally limited to status and validated settings. It authenticates the active console user's effective UID and does not expose arbitrary commands, paths, preference keys, or shutdown operations. Other processes running as the same console user can make the same constrained requests; signed-app identity validation remains future work.

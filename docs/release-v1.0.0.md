# Aigpart Argus 1.0.0

Aigpart Argus is a native task manager for Omarchy, following the interface and features of Argus for Windows.

## Highlights

- Processes in three views: applications, process tree, and flat list; search, sorting, grouping, and a details panel.
- Live CPU, memory, disk, network, and GPU charts, including per-core CPU.
- End processes and trees, set nice priority, efficiency mode, suspend/resume, and automatic per-program rules.
- systemd services, XDG startup items, and `ss` connections with filters and actions.
- Seven days of five-second history in a local SQLite database.
- File-handle search for a file or folder, plus a run-new-task dialog.
- Follows the Omarchy theme, language, and window rounding live; complete Simplified Chinese translation.
- Single instance; `aigpart-argus --toggle` shows or hides the window.

## Install

Requirements: Omarchy with Qt 6, `systemd`, and `iproute2`.

```sh
cd aigpart-argus
bin/build
bin/install
```

The package installs `/usr/bin/aigpart-argus`, a desktop entry, and an icon for the Omarchy launcher.

## Notes

- Wayland has no tray in Omarchy. Use `aigpart-argus --toggle` and bind it in Hyprland if wanted.
- System process actions and disconnecting TCP sockets need root; `systemctl` actions use polkit.
- Some Argus features are not covered yet: optional process columns, per-process network/GPU, SMART details, and deleting services/startup items. See the README for the full list.

# Current installers (grab these)

GitHub web: open this folder and pick **your computer**. Do **not** mix folders.

| Folder | Computer | Packages |
|--------|----------|----------|
| **[rpi/](rpi/)** | Raspberry Pi OS **64-bit** (arm64) | `mscc` .deb (servers, PortAudio, Init, firmware tools) |
| **[windows/](windows/)** | Windows | WPF `mscc-net9-R*-install.exe` |

Each folder has a short **INSTALL.md**.

## Rule (builders and AI)

When a kit is updated, **copy the newest file here** and leave older versions in the builder folder (for example `rpi/mscc-init-gui/`, `mscc-ui/Release/windows-wpf/`).

Scripts that already drop here after a successful build:

- `rpi/mscc-deb/build-deb.sh` → `installers/rpi/`


#!/bin/bash
# Build the mscc .deb (Raspberry Pi OS / any host with dpkg-deb).
# Run from this directory:
#   chmod +x build-deb.sh
#   ./build-deb.sh          # 64-bit Pi OS (arm64), the normal package
#   ./build-deb.sh armhf    # 32-bit Pi OS (armhf)
#
# Version comes from packaging/DEBIAN/control.
# Produces: ./mscc_<version>_<arch>.deb
#
# armhf (2026-11-24): the same package, with the four programs from ../mscc-binaries-armhf
# (ms-sdr, sdrcore-recv, sdrcore-trans, psoc-bootloader) and PortAudio from
# ../mscc-portaudio/armhf (time32, built on squireoaks until 2026-12-04); servers built on
# mscc-zero2 (32-bit Trixie, ~/mscc-32b) from 2026-12-04.
# 2026-12-02: plus a second PortAudio from ../mscc-portaudio/armhf-t64, built on 32-bit Trixie
# (64-bit time_t; the Bookworm copy crashes recv / trans there). Both go to
# /usr/share/mscc/portaudio/time32 and time64; postinst links the right one into /usr/local/lib.
# The scripts come from ../mscc-binaries as usual. The control file in packaging/ stays arm64;
# only the staged copy is changed.
#
set -euo pipefail

ARCH="${1:-arm64}"
case "$ARCH" in
  arm64|armhf) ;;
  *) echo "Usage: $0 [arm64|armhf]" >&2; exit 1 ;;
esac

ROOT="$(cd "$(dirname "$0")" && pwd)"
TREE="$(cd "$ROOT/.." && pwd)"   # worktrees/
PKG="$ROOT/packaging"

BIN_SRC="$TREE/mscc-binaries"
INIT_SRC="$TREE/mscc-init-files-linux"
FACTORY_SRC="$TREE/../factory"
TTY_SRC="$TREE/tty0tty-master/module"
# Black Pill flash scripts (were the proficio-flash-tools package until 1.0.5)
FLASH_SRC="$TREE/../firmware-programmers/rpi/stm32-flash"

VERSION="$(sed -n 's/^Version:[[:space:]]*//p' "$PKG/DEBIAN/control" | head -1 | tr -d '\r')"
[[ -n "$VERSION" ]] || { echo "ERROR: no Version in $PKG/DEBIAN/control" >&2; exit 1; }
OUT="$ROOT/mscc_${VERSION}_${ARCH}.deb"
BIN32_SRC="$TREE/mscc-binaries-armhf"
PA32_SRC="$TREE/mscc-portaudio/armhf"
PA32T64_SRC="$TREE/mscc-portaudio/armhf-t64"

echo "=== MSCC .deb builder ==="
echo "  tree:    $TREE"
echo "  version: $VERSION"
echo "  arch:    $ARCH"
echo "  out:     $OUT"

need_dir() {
  [[ -d "$1" ]] || { echo "ERROR: missing $1" >&2; exit 1; }
}
need_file() {
  [[ -f "$1" ]] || { echo "ERROR: missing $1" >&2; exit 1; }
}

need_dir "$BIN_SRC"
need_dir "$INIT_SRC"
need_dir "$FACTORY_SRC"
need_file "$FACTORY_SRC/iq/proficio-mkii/iq.ini"
need_dir "$TTY_SRC"
need_file "$BIN_SRC/ms-sdr"
need_file "$BIN_SRC/mscc.sh"
need_file "$BIN_SRC/sdrcore-trans"
need_file "$BIN_SRC/sdrcore-recv"
need_file "$BIN_SRC/psoc-bootloader"
need_file "$TTY_SRC/tty0tty.c"
need_file "$TTY_SRC/Makefile"
need_file "$TTY_SRC/99-tty0tty.rules"
need_file "$FLASH_SRC/stm32-app-flash.sh"
need_file "$FLASH_SRC/stm32-bootloader-flash.sh"
need_file "$FLASH_SRC/stm32-app-flash-gui.py"
need_file "$FLASH_SRC/stm32-app-flash.desktop"
need_file "$FLASH_SRC/README.md"
need_file "$PKG/DEBIAN/control"
need_file "$PKG/DEBIAN/postinst"
if [[ "$ARCH" == armhf ]]; then
  for b in ms-sdr sdrcore-recv sdrcore-trans psoc-bootloader; do
    need_file "$BIN32_SRC/$b"
  done
  need_file "$PA32_SRC/libportaudio.so.2.0.0"
  need_file "$PA32T64_SRC/libportaudio.so.2.0.0"
  need_file "$PA32_SRC/pkgconfig/portaudio-2.0.pc"
fi

command -v dpkg-deb >/dev/null || {
  echo "ERROR: dpkg-deb not found. On Pi: sudo apt-get install -y dpkg-dev"
  exit 1
}

# Stage under /tmp so dpkg-deb sees real Unix perms (Windows mounts often force 777)
STAGE="${TMPDIR:-/tmp}/mscc-deb-build-$$"
echo "Staging under $STAGE …"
rm -rf "$STAGE"
mkdir -p "$STAGE"
cp -a "$PKG" "$STAGE/packaging"
PKG="$STAGE/packaging"

rm -rf "$PKG/usr/share/mscc/binaries" "$PKG/usr/share/mscc/init-files" \
       "$PKG/usr/share/mscc/factory" "$PKG/usr/share/mscc/tty0tty"
mkdir -p "$PKG/usr/share/mscc/binaries"
mkdir -p "$PKG/usr/share/mscc/init-files"
mkdir -p "$PKG/usr/share/mscc/factory"
mkdir -p "$PKG/usr/share/mscc/tty0tty/module"
mkdir -p "$PKG/usr/share/mscc/udev"
mkdir -p "$PKG/usr/share/mscc/bin"
mkdir -p "$PKG/usr/share/mscc/systemd/user"
mkdir -p "$PKG/usr/share/applications"

cp -a "$BIN_SRC/." "$PKG/usr/share/mscc/binaries/"
if [[ "$ARCH" == armhf ]]; then
  for b in ms-sdr sdrcore-recv sdrcore-trans psoc-bootloader; do
    cp -a "$BIN32_SRC/$b" "$PKG/usr/share/mscc/binaries/$b"
  done
fi
# Drop legacy ALSA digi helper, old mscc-init CLI (use mscc-init-gui) and editor backups
rm -f "$PKG/usr/share/mscc/binaries/audio-setup" \
      "$PKG/usr/share/mscc/binaries/mscc-init" \
      "$PKG/usr/share/mscc/binaries/"*.bak* 2>/dev/null || true
chmod 755 "$PKG/usr/share/mscc/binaries/"* || true
if [[ -f "$PKG/usr/share/mscc/binaries/audio-setup" ]]; then
  echo "ERROR: audio-setup must not be packaged" >&2
  exit 1
fi
echo "  ms-sdr:      $(wc -c < "$PKG/usr/share/mscc/binaries/ms-sdr") bytes"
echo "  sdrcore-recv:$(wc -c < "$PKG/usr/share/mscc/binaries/sdrcore-recv") bytes"
echo "  sdrcore-trans:$(wc -c < "$PKG/usr/share/mscc/binaries/sdrcore-trans") bytes"
echo "  psoc-bootloader:  $(wc -c < "$PKG/usr/share/mscc/binaries/psoc-bootloader") bytes"

# Each program must match the package's architecture. Refuse Ubuntu-laptop (amd64) binaries.
if [[ "$ARCH" == armhf ]]; then
  if ! command -v readelf >/dev/null 2>&1; then
    echo "ERROR: readelf needed to check the 32-bit programs (sudo apt-get install -y binutils)" >&2
    exit 1
  fi
  for b in ms-sdr sdrcore-recv sdrcore-trans psoc-bootloader; do
    f="$PKG/usr/share/mscc/binaries/$b"
    if ! readelf -h "$f" 2>/dev/null | grep -q 'Class:[[:space:]]*ELF32' ||
       ! readelf -h "$f" 2>/dev/null | grep -q 'Machine:[[:space:]]*ARM$'; then
      echo "ERROR: $b is not 32-bit ARM, refuse to build the armhf .deb" >&2
      file "$f" >&2 || true
      exit 1
    fi
  done
  echo "  arch:    32-bit ARM OK"
elif command -v readelf >/dev/null 2>&1; then
  for b in ms-sdr sdrcore-recv sdrcore-trans psoc-bootloader; do
    f="$PKG/usr/share/mscc/binaries/$b"
    [[ -f "$f" ]] || { echo "ERROR: missing $f" >&2; exit 1; }
    if ! readelf -h "$f" 2>/dev/null | grep -qi 'AArch64\|ARM aarch64'; then
      echo "ERROR: $b is not AArch64 — refuse to build arm64 .deb" >&2
      file "$f" >&2
      echo "Do not copy this laptop's \$HOME/mscc binaries into mscc-binaries/." >&2
      echo "Build servers on the Pi, then copy those ELFs into mscc-binaries/." >&2
      exit 1
    fi
  done
  echo "  arch:    AArch64 OK"
fi

# Re-copy virtual-audio assets from packaging source (stage wiped partial trees carefully)
if [[ -f "$ROOT/packaging/usr/share/mscc/bin/mscc-virtual-audio.sh" ]]; then
  cp -a "$ROOT/packaging/usr/share/mscc/bin/mscc-virtual-audio.sh" "$PKG/usr/share/mscc/bin/"
  chmod 755 "$PKG/usr/share/mscc/bin/mscc-virtual-audio.sh"
else
  echo "ERROR: missing mscc-virtual-audio.sh" >&2
  exit 1
fi
if [[ -f "$ROOT/packaging/usr/share/mscc/bin/mscc-desktop-ctl.sh" ]]; then
  cp -a "$ROOT/packaging/usr/share/mscc/bin/mscc-desktop-ctl.sh" "$PKG/usr/share/mscc/bin/"
  chmod 755 "$PKG/usr/share/mscc/bin/mscc-desktop-ctl.sh"
else
  echo "ERROR: missing mscc-desktop-ctl.sh" >&2
  exit 1
fi
if [[ -f "$ROOT/packaging/usr/share/mscc/bin/mscc-status-report" ]]; then
  cp -a "$ROOT/packaging/usr/share/mscc/bin/mscc-status-report" "$PKG/usr/share/mscc/bin/"
  chmod 755 "$PKG/usr/share/mscc/bin/mscc-status-report"
else
  echo "ERROR: missing mscc-status-report" >&2
  exit 1
fi
# Black Pill flash tools: stm32-app-flash (USB DFU) / stm32-bootloader-flash (ST-Link)
rm -rf "$PKG/usr/share/mscc/flash-tools"
mkdir -p "$PKG/usr/share/mscc/flash-tools" "$PKG/usr/bin"
for f in stm32-app-flash.sh stm32-bootloader-flash.sh stm32-app-flash-gui.py README.md; do
  tr -d '\r' < "$FLASH_SRC/$f" > "$PKG/usr/share/mscc/flash-tools/$f"
done
chmod 755 "$PKG/usr/share/mscc/flash-tools/"*.sh "$PKG/usr/share/mscc/flash-tools/stm32-app-flash-gui.py"
chmod 644 "$PKG/usr/share/mscc/flash-tools/README.md"
ln -sf "../share/mscc/flash-tools/stm32-app-flash.sh"   "$PKG/usr/bin/stm32-app-flash"
ln -sf "../share/mscc/flash-tools/stm32-bootloader-flash.sh" "$PKG/usr/bin/stm32-bootloader-flash"
# window "Black Pill Firmware Update" (Ron 2026-11-12), drives stm32-app-flash.sh
ln -sf "../share/mscc/flash-tools/stm32-app-flash-gui.py" "$PKG/usr/bin/stm32-app-flash.gui"
mkdir -p "$PKG/usr/share/applications"
tr -d '\r' < "$FLASH_SRC/stm32-app-flash.desktop" > "$PKG/usr/share/applications/mscc-blackpill-flash.desktop"
chmod 644 "$PKG/usr/share/applications/mscc-blackpill-flash.desktop"
grep -q 'X-MSCC' "$PKG/usr/share/applications/mscc-blackpill-flash.desktop"
echo "  flash-tools: stm32-app-flash, stm32-app-flash.gui, stm32-bootloader-flash"

# ---------------------------------------------------------------------------------------------
# mscc 1.0.79 (Ron 2026-11-10): one Pi package. The servers package now also carries what used to
# be the separate mscc-portaudio, mscc-init, mscc-volume and mscc-firmware packages, plus the
# Black Pill firmware. Firmware = the same files as the Windows installer (stage.ps1 fills
# mscc-ui/installer/windows/payload first). The old packages are Conflicts/Replaces in control.
WIN_PAYLOAD="$TREE/../mscc-ui/installer/windows/payload"

# PSoC radio firmware -> /usr/share/mscc/firmware/<RadioName>/ (where Firmware Upload looks)
FW_SRC="$WIN_PAYLOAD/PSoC Firmware"
need_dir "$FW_SRC"
rm -rf "$PKG/usr/share/mscc/firmware"
mkdir -p "$PKG/usr/share/mscc/firmware"
fw_count=0
FW_RADIOS=(
  Proficio-Legacy:Proficio-legacy
  Proficio-MKII-PTT:Proficio-MKII-PTT
  Proficio-MKII-ATU:Proficio-MKII-ATU
  Geminus-Legacy:Geminus-legacy
  Geminus-MKII:Geminus-MKII
  Ultimus-Legacy:Ultimus-Legacy
  Ultimus-MKII-ATU:Ultimus-MKII-ATU
  Ultimus-MKII-PTT:Ultimus-MKII-PTT
)
for entry in "${FW_RADIOS[@]}"; do
  radio="${entry%%:*}"
  winfolder="${entry##*:}"
  need_dir "$FW_SRC/$winfolder"
  # Two files of the same version since 2026-12-15: -WinUSB and -Zadig (USB driver on Windows
  # only; Linux works with either). Both are shipped, like the Windows installer.
  mkdir -p "$PKG/usr/share/mscc/firmware/$radio"
  for v in WinUSB Zadig; do
    shopt -s nullglob
    cy=( "$FW_SRC/$winfolder"/*-[0-9]*.[0-9]*-$v.cyacd )
    hx=( "$FW_SRC/$winfolder"/*-[0-9]*.[0-9]*-$v.hex )
    shopt -u nullglob
    if [[ ${#cy[@]} -ne 1 || ${#hx[@]} -ne 1 ]]; then
      echo "ERROR: firmware $radio needs one versioned -$v .cyacd and .hex in $winfolder (got ${#cy[@]}/${#hx[@]})" >&2
      exit 1
    fi
    [[ "$(basename "${cy[0]}" .cyacd)" == "$(basename "${hx[0]}" .hex)" ]] || {
      echo "ERROR: firmware $radio -$v cyacd/hex version mismatch" >&2
      exit 1
    }
    install -m 644 "${cy[0]}" "${hx[0]}" "$PKG/usr/share/mscc/firmware/$radio/"
    echo "  firmware:    $radio $(basename "${cy[0]}" .cyacd)"
    fw_count=$((fw_count + 2))
  done
done
[[ "$fw_count" -eq 32 ]] || { echo "ERROR: expected 32 firmware files, got $fw_count" >&2; exit 1; }

# Black Pill (STM32F411, 25 MHz board) firmware -> /usr/share/mscc/firmware/black-pill/
BP_SRC="$WIN_PAYLOAD/Black Pill Firmware"
need_dir "$BP_SRC"
mkdir -p "$PKG/usr/share/mscc/firmware/black-pill"
# stage.ps1 puts exactly one versioned set in the payload: BlackPill-25MHz-<ver>-app.bin + -boot-app.bin
bp_app=()
shopt -s nullglob
for f in "$BP_SRC"/BlackPill-25MHz-*-app.bin; do
  [[ "$f" == *-boot-app.bin ]] || bp_app+=("$f")
done
shopt -u nullglob
[[ ${#bp_app[@]} -eq 1 ]] || { echo "ERROR: expected one BlackPill-25MHz-<ver>-app.bin in $BP_SRC, got ${#bp_app[@]} (run stage.ps1)" >&2; exit 1; }
bp_boot="${bp_app[0]%-app.bin}-boot-app.bin"
for f in "${bp_app[0]}" "$bp_boot" "$BP_SRC/bootload-PA8.bin"; do
  need_file "$f"
  install -m 644 "$f" "$PKG/usr/share/mscc/firmware/black-pill/"
done
echo "  firmware:    black-pill $(basename "${bp_app[0]}"), $(basename "$bp_boot"), bootload-PA8.bin"

# Keyer (PIC on the daughter board, 1.0.83): Keyer-MCU-app / -full-<date>.hex (stage.ps1 puts the
# newest pair in the payload) -> /usr/share/mscc/firmware/keyer/; update tool keyer-flash (command
# line) + keyer-flash.gui (window, menu "Keyer Firmware Update") from firmware-programmers/keyer-flash.
KF_FW="$WIN_PAYLOAD/Keyer Firmware"
KF_SRC="$TREE/../firmware-programmers/keyer-flash"
need_dir "$KF_FW"
mkdir -p "$PKG/usr/share/mscc/firmware/keyer"
shopt -s nullglob
kf_hex=( "$KF_FW"/Keyer-MCU-app-*.hex "$KF_FW"/Keyer-MCU-full-*.hex )
shopt -u nullglob
[[ ${#kf_hex[@]} -eq 2 ]] || { echo "ERROR: expected one Keyer-MCU-app and one Keyer-MCU-full .hex in $KF_FW, got ${#kf_hex[@]} (run stage.ps1)" >&2; exit 1; }
install -m 644 "${kf_hex[@]}" "$PKG/usr/share/mscc/firmware/keyer/"
for f in keyer-flash.py keyer-flash-gui.py; do
  need_file "$KF_SRC/$f"
  tr -d '\r' < "$KF_SRC/$f" > "$PKG/usr/share/mscc/bin/$f"
  chmod 755 "$PKG/usr/share/mscc/bin/$f"
done
need_file "$KF_SRC/keyer-flash.desktop"
tr -d '\r' < "$KF_SRC/keyer-flash.desktop" > "$PKG/usr/share/applications/mscc-keyer-flash.desktop"
chmod 644 "$PKG/usr/share/applications/mscc-keyer-flash.desktop"
grep -q 'X-MSCC' "$PKG/usr/share/applications/mscc-keyer-flash.desktop"
echo "  keyer:       $(basename "${kf_hex[0]}"), $(basename "${kf_hex[1]}"), keyer-flash, keyer-flash.gui"

# PortAudio with Pulse + ALSA (was mscc-portaudio): library, headers (servers are built on the
# Pi) and pkg-config into /usr/local. postinst registers /usr/local/lib (mscc.conf); recv / trans
# also have it as RUNPATH.
PA_DEB="$TREE/mscc-portaudio/mscc-portaudio_19.8.3_arm64.deb"
need_file "$PA_DEB"
rm -rf "$STAGE/pa"
mkdir -p "$STAGE/pa"
dpkg-deb -x "$PA_DEB" "$STAGE/pa"
need_file "$STAGE/pa/usr/local/lib/libportaudio.so.19.8"
mkdir -p "$PKG/usr/local"
cp -a "$STAGE/pa/usr/local/." "$PKG/usr/local/"
rm -rf "$STAGE/pa"
if [[ "$ARCH" == armhf ]]; then
  # 32-bit libraries + pkg-config (headers above are the same for both). Two copies:
  # time32 = Bookworm, time64 = Trixie (64-bit time_t). The package does NOT own
  # /usr/local/lib/libportaudio.so*: postinst links the right copy there, postrm removes the links.
  rm -f "$PKG/usr/local/lib/"libportaudio.so*
  PAD="$PKG/usr/share/mscc/portaudio"
  install -d -m 755 "$PAD/time32" "$PAD/time64"
  install -m 755 "$PA32_SRC/libportaudio.so.2.0.0" "$PAD/time32/"
  install -m 755 "$PA32T64_SRC/libportaudio.so.2.0.0" "$PAD/time64/"
  install -m 644 "$PA32_SRC/pkgconfig/portaudio-2.0.pc" "$PKG/usr/local/lib/pkgconfig/portaudio-2.0.pc"
  for t in time32 time64; do
    readelf -h "$PAD/$t/libportaudio.so.2.0.0" | grep -q 'Class:[[:space:]]*ELF32' || {
      echo "ERROR: $t libportaudio.so.2.0.0 is not 32-bit" >&2; exit 1; }
  done
  cmp -s "$PAD/time32/libportaudio.so.2.0.0" "$PAD/time64/libportaudio.so.2.0.0" && {
    echo "ERROR: time32 and time64 PortAudio are the same file" >&2; exit 1; }
fi
echo "  portaudio:   $(ls "$PKG/usr/local/lib" | tr '\n' ' ')"
[[ "$ARCH" == armhf ]] && echo "  portaudio:   32-bit copies in /usr/share/mscc/portaudio/time32 + time64 (postinst links one)"

# MSCC Init (was mscc-init): GUI + text wizard
INITGUI_SRC="$TREE/mscc-init-gui"
need_dir "$INITGUI_SRC/mscc_init_gui"
mkdir -p "$PKG/usr/share/mscc-init-gui/mscc_init_gui" "$PKG/usr/bin" "$PKG/usr/share/doc/mscc"
for f in "$INITGUI_SRC/mscc_init_gui/"*.py; do
  tr -d '\r' < "$f" > "$PKG/usr/share/mscc-init-gui/mscc_init_gui/$(basename "$f")"
done
cat >"$PKG/usr/bin/mscc-init-gui" <<'EOF'
#!/usr/bin/env python3
import sys
sys.path.insert(0, "/usr/share/mscc-init-gui")
from mscc_init_gui.app import main
if __name__ == "__main__":
    main()
EOF
cat >"$PKG/usr/bin/mscc-init" <<'EOF'
#!/usr/bin/env python3
import sys
sys.path.insert(0, "/usr/share/mscc-init-gui")
from mscc_init_gui.cli import main
if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        print("\nCancelled - files written so far are kept.")
        sys.exit(130)
EOF
tr -d '\r' < "$INITGUI_SRC/packaging/usr/share/applications/mscc-init-gui.desktop" \
  > "$PKG/usr/share/applications/mscc-init-gui.desktop"
[[ -f "$INITGUI_SRC/README-MSCC-INIT-GUI.md" ]] && \
  tr -d '\r' < "$INITGUI_SRC/README-MSCC-INIT-GUI.md" > "$PKG/usr/share/doc/mscc/README-MSCC-INIT-GUI.md"
echo "  mscc-init:   mscc-init-gui, mscc-init"

# MSCC Volume (was mscc-volume)
VOL_SRC="$TREE/mscc-volume"
need_file "$VOL_SRC/mscc-volume.py"
tr -d '\r' < "$VOL_SRC/mscc-volume.py" > "$PKG/usr/bin/mscc-volume"
tr -d '\r' < "$VOL_SRC/packaging/usr/share/applications/mscc-volume.desktop" \
  > "$PKG/usr/share/applications/mscc-volume.desktop"
chmod 755 "$PKG/usr/bin/mscc-init-gui" "$PKG/usr/bin/mscc-init" "$PKG/usr/bin/mscc-volume"
find "$PKG/usr/share/mscc-init-gui" -type d -exec chmod 755 {} \;
find "$PKG/usr/share/mscc-init-gui" -type f -exec chmod 644 {} \;
echo "  mscc-volume: mscc-volume"

if [[ -f "$ROOT/packaging/usr/share/mscc/bin/psoc-bootloader.gui" ]]; then
  cp -a "$ROOT/packaging/usr/share/mscc/bin/psoc-bootloader.gui" "$PKG/usr/share/mscc/bin/"
  chmod 755 "$PKG/usr/share/mscc/bin/psoc-bootloader.gui"
else
  echo "ERROR: missing psoc-bootloader.gui" >&2
  exit 1
fi
if [[ -d "$ROOT/packaging/usr/share/applications" ]]; then
  cp -a "$ROOT/packaging/usr/share/applications/." "$PKG/usr/share/applications/"
  chmod 644 "$PKG/usr/share/applications/"*.desktop 2>/dev/null || true
fi
# Custom desktop menu category "MSCC" (X-MSCC)
mkdir -p "$PKG/usr/share/desktop-directories"
mkdir -p "$PKG/etc/xdg/menus/applications-merged"
if [[ -f "$ROOT/packaging/usr/share/desktop-directories/mscc.directory" ]]; then
  cp -a "$ROOT/packaging/usr/share/desktop-directories/mscc.directory" \
        "$PKG/usr/share/desktop-directories/"
  chmod 644 "$PKG/usr/share/desktop-directories/mscc.directory"
else
  echo "ERROR: missing mscc.directory" >&2
  exit 1
fi
if [[ -f "$ROOT/packaging/etc/xdg/menus/applications-merged/mscc.menu" ]]; then
  cp -a "$ROOT/packaging/etc/xdg/menus/applications-merged/mscc.menu" \
        "$PKG/etc/xdg/menus/applications-merged/"
  chmod 644 "$PKG/etc/xdg/menus/applications-merged/mscc.menu"
else
  echo "ERROR: missing mscc.menu" >&2
  exit 1
fi
grep -q 'X-MSCC' "$PKG/usr/share/applications/mscc-start.desktop"
grep -q 'X-MSCC' "$PKG/usr/share/applications/mscc-stop.desktop"
grep -q 'X-MSCC' "$PKG/usr/share/applications/mscc-status.desktop"
grep -q 'X-MSCC' "$PKG/usr/share/applications/mscc-bootloader.desktop"
need_file "$ROOT/packaging/usr/share/mscc/bin/psoc-bootloader.gui"
need_file "$ROOT/packaging/usr/share/applications/mscc-bootloader.desktop"
grep -q 'mscc-desktop-ctl' "$PKG/usr/share/applications/mscc-start.desktop"
grep -q 'mscc-desktop-ctl status' "$PKG/usr/share/applications/mscc-status.desktop"
grep -q 'mscc-status-report' "$PKG/usr/share/mscc/binaries/mscc.sh"
grep -q 'mscc-desktop-ctl' "$PKG/DEBIAN/postinst"
if [[ -f "$ROOT/packaging/usr/share/mscc/systemd/user/mscc-virtual-audio.service" ]]; then
  cp -a "$ROOT/packaging/usr/share/mscc/systemd/user/mscc-virtual-audio.service" \
        "$PKG/usr/share/mscc/systemd/user/"
  chmod 644 "$PKG/usr/share/mscc/systemd/user/mscc-virtual-audio.service"
else
  echo "ERROR: missing mscc-virtual-audio.service" >&2
  exit 1
fi
# No hard-coded user homes in packaged scripts
if grep -rE '/home/ron|/home/[a-zA-Z0-9]+/' "$PKG/usr/share/mscc/bin" "$PKG/usr/share/mscc/systemd" 2>/dev/null; then
  echo "ERROR: hard-coded home path in package scripts" >&2
  exit 1
fi
grep -q 'VirtualA' "$PKG/usr/share/mscc/bin/mscc-virtual-audio.sh"
grep -q 'mscc-virtual-audio' "$PKG/DEBIAN/postinst"

echo "Staging init files…"
cp -a "$INIT_SRC/." "$PKG/usr/share/mscc/init-files/"

echo "Staging factory templates…"
cp -a "$FACTORY_SRC/." "$PKG/usr/share/mscc/factory/"

echo "Staging udev…"
if [[ -d "$ROOT/packaging/usr/share/mscc/udev" ]]; then
  cp -a "$ROOT/packaging/usr/share/mscc/udev/." "$PKG/usr/share/mscc/udev/" 2>/dev/null || true
fi

echo "Staging tty0tty module sources (no prebuilt .ko)…"
cp -a "$TTY_SRC/Makefile" "$TTY_SRC/tty0tty.c" "$TTY_SRC/99-tty0tty.rules" \
      "$PKG/usr/share/mscc/tty0tty/module/"
for f in dkms.conf tty0tty.conf; do
  [[ -f "$TTY_SRC/$f" ]] && cp -a "$TTY_SRC/$f" "$PKG/usr/share/mscc/tty0tty/module/" || true
done

# tty0tty kernel hooks (1.0.74): rebuild /dev/tnt* support after a kernel update
need_file "$ROOT/packaging/usr/share/mscc/bin/mscc-tty0tty-kernel"
need_file "$ROOT/packaging/etc/kernel/postinst.d/mscc-tty0tty"
need_file "$ROOT/packaging/etc/kernel/header_postinst.d/mscc-tty0tty"
for f in usr/share/mscc/bin/mscc-tty0tty-kernel etc/kernel/postinst.d/mscc-tty0tty \
         etc/kernel/header_postinst.d/mscc-tty0tty; do
  mkdir -p "$(dirname "$PKG/$f")"
  tr -d '\r' < "$ROOT/packaging/$f" > "$PKG/$f"
  chmod 755 "$PKG/$f"
done
echo "  kernel hooks: tty0tty rebuilt on kernel / header install"

# Permissions for maintainer scripts (must work on real Linux FS)
chmod 755 "$PKG/DEBIAN"
chmod 755 "$PKG/DEBIAN/postinst" "$PKG/DEBIAN/prerm" "$PKG/DEBIAN/postrm"
chmod 644 "$PKG/DEBIAN/control"
find "$PKG" -type d -exec chmod 755 {} \;

if [[ "$ARCH" == armhf ]]; then
  C="$PKG/DEBIAN/control"
  sed -i -e 's/^Architecture: arm64/Architecture: armhf/' \
         -e 's/Raspberry Pi OS (64-bit)/Raspberry Pi OS (32-bit)/' \
         -e 's/^ Supported platform: .*/ Supported platform: Raspberry Pi OS 32-bit (Bookworm or Trixie) on Pi 4 \/ Pi 5 \/ Zero 2 W./' \
         -e 's/^Recommends: linux-headers-rpi-v8 | linux-headers-rpi-2712,/Recommends: linux-headers-rpi-v7l | linux-headers-rpi-v7,/' "$C"
  grep -q '^Architecture: armhf' "$C" || { echo "ERROR: control Architecture not changed" >&2; exit 1; }
  grep -q '^Recommends: linux-headers-rpi-v7l' "$C" || { echo "ERROR: control Recommends not changed" >&2; exit 1; }
fi

# Installed-Size in KB
SIZE_KB=$(du -sk "$PKG" | awk '{print $1}')
if grep -q '^Installed-Size:' "$PKG/DEBIAN/control"; then
  sed -i "s/^Installed-Size:.*/Installed-Size: $SIZE_KB/" "$PKG/DEBIAN/control" 2>/dev/null \
    || sed -i '' "s/^Installed-Size:.*/Installed-Size: $SIZE_KB/" "$PKG/DEBIAN/control"
fi

echo "Building package…"
rm -f "$OUT"
dpkg-deb --root-owner-group --build "$PKG" "$OUT"
rm -rf "$STAGE"
echo
echo "OK: $OUT"
ls -la "$OUT"
echo
if [[ "$ARCH" == armhf ]]; then
  echo "Install on Raspberry Pi OS (32-bit, Pi 4/5):"
  echo "  sudo apt install -y ./mscc_${VERSION}_armhf.deb"
else
  echo "Install on Raspberry Pi OS (64-bit, Pi 4/5):"
  echo "  ./install-mscc.sh ./mscc_${VERSION}_arm64.deb"
  echo "  # or: sudo apt install -y ./mscc_${VERSION}_arm64.deb"
fi
echo "Current kit copy: installers/rpi/"
echo
echo "Then as normal user:"
echo "  systemctl --user enable --now mscc-virtual-audio   # if sinks missing"
echo "  mscc-init-gui # operator audio (MSCC Init, in this package)"
echo "  mscc start    # or desktop menu: MSCC Start / MSCC Stop"
echo "  # PortAudio (Pulse + ALSA) is in this package: /usr/local/lib"

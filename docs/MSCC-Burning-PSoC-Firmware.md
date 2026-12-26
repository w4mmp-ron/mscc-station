# Burning PSoC Radio Firmware

2026-12-15

For radios with the original Cypress PSoC processor: Proficio, Geminus and Ultimus, Legacy and MKII. A radio fitted with a Black Pill uses **MSCC Burning Black Pill Firmware** instead.

## The two kinds of burn

| Burn | When | Tool | File |
| --- | --- | --- | --- |
| **Update** | The radio already has its LOADER (every shipped radio) | USB cable and the boot shunt | `<Radio>-<version>-WinUSB.cyacd` or `-Zadig.cyacd` |
| **Virgin PSoC** | A new chip, or one whose LOADER is gone | MiniProg3 and PSoC Programmer (Windows only) | `<Radio>-<version>-WinUSB.hex` or `-Zadig.hex` |

- The `.cyacd` file is the radio firmware only. It needs the LOADER (the PSoC's bootloader), and an update never changes the LOADER.
- The `.hex` file is the whole chip: LOADER and firmware together. Burn it only on a virgin chip.
- **Pick the folder that matches your radio exactly**, for example Proficio MKII PTT, not ATU. The wrong file loads, but the radio won't work properly.

Each MSCC installer carries the newest firmware for every radio, so you never download it separately. After installing over an older MSCC, start the client once: it removes the old firmware files, so only the current ones are left.

## WinUSB or Zadig: which file

Every firmware comes as two files with the same version number. They differ only in the Windows USB driver the radio uses.

| File | Windows driver | Pick it when |
| --- | --- | --- |
| `-WinUSB` | Windows' own driver, installs itself when the radio is plugged in | You use MSCC. This is the normal choice. |
| `-Zadig` | libusb-win32, installed with Zadig | You also use a program that needs the Zadig driver, such as HDSDR. |

- **Don't mix them on Windows.** The `-WinUSB` firmware on a PC that still has the Zadig driver stops answering in CW. Moving to `-WinUSB`: remove the Zadig driver (**Remove the Zadig driver** below).
- **Raspberry Pi and Ubuntu:** either file works. Pick `-WinUSB`, unless the radio is also used on a Windows PC with the Zadig driver.

## Before you start

1. **Stop the MSCC servers.** The tools need the radio's USB connection to themselves.
2. Keep the radio's USB cable plugged in to the computer that runs the servers.
3. **Move the boot shunt only with the radio off.**
4. Don't unplug or power off during a burn. It takes under a minute.
5. An update keeps your calibration and settings.

### Putting the radio in LOADER mode (updates)

1. Power the radio off. Leave the USB cable connected.
2. Put the shunt on the two boot pins of the **BOOT1** header (the pair joined by a printed U on the board).
3. Power the radio on. The LED blinks **LOADER** in Morse. If it doesn't, power off and move the shunt.

After the update: power off, take the shunt off the boot pins, and power on.

## Windows

The installer puts everything under `C:\mscc-net9`:

| What | Where |
| --- | --- |
| Firmware files, one folder per radio | **`C:\mscc-net9\PSoC Firmware\<Radio>\`** (`.cyacd` and `.hex`) |
| USB updater | `C:\mscc-net9\PSoC Firmware\PSoC Programmer\bootloader.exe` (window **USB Bootloader Host**) |

Close the MSCC client and the servers first.

### Update over USB

No Zadig is needed: the updater uses a driver that comes with Windows. Don't run Zadig while the radio blinks LOADER.

The updater needs Microsoft's **.NET Framework 3.5**, which Windows 10 and 11 don't turn on by default. It is separate from the .NET 9 runtime that MSCC uses. If Windows offers to install .NET Framework 3.5 when you start `bootloader.exe`, accept, wait for it to finish, then start `bootloader.exe` again. It needs the internet, and only once per PC.

1. Put the radio in LOADER mode (see **Before you start**).
2. Run `bootloader.exe`. Wait until **USB HID State** shows **Connected**. Leave Vendor ID `4b4`, Product ID `b71d` and the Security Key as they are.
3. Click **Load File**, open `C:\mscc-net9\PSoC Firmware\<your radio>\` and pick the `-WinUSB.cyacd` file (`-Zadig.cyacd` if you keep the Zadig driver, see **WinUSB or Zadig**).
4. Click **Program**. The Status Log says **Bootload successful !!**.
5. Power off, take the shunt off the boot pins, and power on.
6. Start MSCC and connect. The title bar shows the new **FW** number.
7. With the `-WinUSB` file: if this PC has the Zadig driver, remove it once (next section).

### Remove the Zadig driver (once per PC)

Only for the `-WinUSB` firmware. It needs no Zadig: Windows installs its own driver (WinUSB) when the radio is plugged in. If the Zadig driver is still on the PC, the radio stops answering in CW. Remove it after the update:

1. Close MSCC.
2. Open Device Manager (right-click the Start button, then **Device Manager**).
3. Expand **libusb-win32 devices**. Right-click **Multus SDR Control (Interface 0)** and choose **Uninstall device**.
4. Tick **Delete the driver software for this device** and click **Uninstall**.
5. Unplug the radio's USB cable, wait 5 seconds and plug it back in.
6. **Multus SDR Control** now shows under **Universal Serial Bus devices**. Start MSCC.

No **libusb-win32 devices** entry means there is no Zadig driver: nothing to do.

### Virgin PSoC (MiniProg3)

This is factory work. You need a **MiniProg3** and Cypress (Infineon) **PSoC Programmer**, which is a free download. The MSCC installer doesn't include it.

1. Connect the MiniProg3 to the radio's PSoC programming header and to the PC.
2. Open PSoC Programmer and select the MiniProg3 under **Port Selection**.
3. Click **File Load** and pick `C:\mscc-net9\PSoC Firmware\<your radio>\<Radio>-<version>-WinUSB.hex` (or `-Zadig.hex`, see **WinUSB or Zadig**).
4. Click **Program**, and wait for it to finish and verify.
5. Disconnect the MiniProg3, power the radio off and on, and connect with MSCC. The title bar shows the **FW** number.

From then on, updates go over USB with the `.cyacd` file of the same kind.

## Raspberry Pi

The `mscc` package installs the updater, the firmware and the USB rules. No `sudo` is needed.

| What | Where |
| --- | --- |
| Firmware files, one folder per radio | **`/usr/share/mscc/firmware/<Radio>/`** (`.cyacd` and `.hex`) |
| USB updater | Menu **MSCC → Firmware Upload**, or `psoc-bootloader` |

Stop the servers first: menu **MSCC Stop**, or `mscc stop`.

### Update over USB

1. Put the radio in LOADER mode (see **Before you start**).
2. Menu **MSCC → Firmware Upload**.
3. **Load File** opens in the firmware folder. Pick your radio's `-WinUSB.cyacd` file (see **WinUSB or Zadig**).
4. Wait for **Connected**, then click **Program**.
5. Power off, take the shunt off the boot pins, and power on. Start the servers and check the **FW** number in the client.

Command line:
```
psoc-bootloader /usr/share/mscc/firmware/<Radio>/<Radio>-<version>-WinUSB.cyacd
```

### Virgin PSoC

PSoC Programmer runs on Windows only. Burn a virgin PSoC on a Windows PC (see **Windows**), then update it from the Pi as normal.

## Ubuntu

The Ubuntu `mscc` package (amd64) installs the same updater, firmware and USB rules as the Pi, in the same places:

| What | Where |
| --- | --- |
| Firmware files, one folder per radio | **`/usr/share/mscc/firmware/<Radio>/`** (`.cyacd` and `.hex`) |
| USB updater | Menu **Firmware Upload**, or `psoc-bootloader` |

Stop the servers first (`mscc stop`), then follow the **Raspberry Pi** steps above. A virgin PSoC is burned on Windows, as on the Pi.

## If something goes wrong

| What you see | What to do |
| --- | --- |
| "The MSCC servers are running" | Stop the servers, then run the updater again. |
| The LED doesn't blink LOADER | The shunt is on the wrong pins. Power off, move it, power on. |
| The updater never shows **Connected** | Check the USB cable and the LOADER blink. On Windows, don't run Zadig while in LOADER. |
| The radio doesn't work after the update | Check you used the folder for your exact radio, and update again with the right file. |
| After the update the radio stops answering in CW (Windows) | `-WinUSB` firmware with the Zadig driver still on the PC. Remove the Zadig driver (**Remove the Zadig driver** above), or update with the `-Zadig` file. |
| HDSDR or another program can't find the radio (Windows) | It needs the Zadig driver: update with the `-Zadig` file and install the driver with Zadig. |
| An update stopped part way | Run it again. An update never changes the LOADER, so the radio can always take a new one. |
| No LOADER blink at all, even with the shunt right | The LOADER may be gone. The chip needs the virgin burn with a MiniProg3. |

Still stuck? Post on the Multus forum, <https://multussdr.groups.io/g/main/topics>, with the tool's messages.

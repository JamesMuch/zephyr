# Persistent QSPI boot for the Arty Z7-20 from WSL

How to flash a Zephyr application (`BOOT.bin`) into the Arty Z7-20's onboard
QSPI flash so it boots standalone on every power-up — **no host, no JTAG, no
OpenOCD** — driven entirely from **WSL2** using **Vivado Lab Edition (Linux)**.

This is the procedure that actually worked after the Windows `program_flash`
path proved to be a dead end (see [Why not Windows program_flash](#why-not-windows-program_flash)).

- Board: Digilent Arty Z7-20 (Zynq-7000 XC7Z020)
- Host: Windows + WSL2 (Ubuntu), onboard FT2232 JTAG/UART forwarded with `usbipd`
- Tool: AMD/Xilinx **Vivado Lab Edition 2023.2** installed *inside WSL*

---

## 0. TL;DR

```bash
# one-time: build BOOT.bin (bootgen), install Vivado Lab Edition in WSL, apply 2 WSL fixes
# then, each time you want to (re)flash QSPI:

# 1. forward the cable into WSL
powershell.exe -Command "usbipd attach --wsl --busid 1-8"

# 2. start hw_server (Linux) with the env fixes
source /home/james/Xilinx/Vivado_Lab/2023.2/settings64.sh
export LD_LIBRARY_PATH=~/viv_compat_libs:$LD_LIBRARY_PATH
hw_server &

# 3. board: set JP4 = JTAG, power on
# 4. program QSPI
vivado_lab -mode batch -source program_qspi.tcl

# 5. board: set JP4 = QSPI, power-cycle -> boots from flash
```

---

## 1. Build the boot image (`BOOT.bin`)

A Zynq `BOOT.bin` bundles the three artifacts that the JTAG flow injects by hand
(FSBL replaces `ps7_init` + level shifters; bitstream replaces `pld load`;
the app replaces `load_image`/`resume`):

| Partition | File | Load / Exec |
|-----------|------|-------------|
| 1. FSBL (bootloader) | `arty_z7_walkthrough/platform/zynq_fsbl/build/fsbl.elf` | OCM `0x0` |
| 2. Bitstream | `…/impl_1/design_1_wrapper.bit` | PL |
| 3. Application | `build-led/zephyr/zephyr.elf` | DDR `0x00100000` / exec `0x00102b7c` |

`bootgen` only ships in the **Windows** Vitis install, and a Windows `.exe`
can't read WSL `/home` paths — so stage the inputs under `/mnt/c/...` and use
Windows-absolute paths in the BIF.

`boot.bif`:

```
//arch = zynq; split = false; format = BIN
the_ROM_image:
{
	[bootloader]C:\Users\james\boot_arty\fsbl.elf
	C:\Users\james\boot_arty\design_1_wrapper.bit
	C:\Users\james\boot_arty\zephyr.elf
}
```

Generate and verify:

```bash
cmd.exe /c "C:\Xilinx\Vitis\2023.2\bin\bootgen.bat -arch zynq \
    -image C:\Users\james\boot_arty\boot.bif \
    -o C:\Users\james\boot_arty\BOOT.bin -w on"

# verify partition table: zephyr must show load 0x00100000 / exec 0x00102b7c
cmd.exe /c "C:\Xilinx\Vitis\2023.2\bin\bootgen.bat -arch zynq -read C:\Users\james\boot_arty\BOOT.bin"
```

---

## 2. One-time WSL setup

### 2a. Install Vivado Lab Edition (Linux) inside WSL

You do **not** need full Vivado/Vitis (~100 GB). **Lab Edition** (~30–40 GB)
includes `hw_server` + the Hardware-Manager flash flow.

Download the **Unified Installer for Linux** (`FPGAs_AdaptiveSoCs_Unified_2023.2_*_Lin64.bin`)
from the AMD site, then run it **headless** (the WSLg GUI was unreliable here):

```bash
chmod +x FPGAs_AdaptiveSoCs_Unified_2023.2_*_Lin64.bin
./FPGAs_AdaptiveSoCs_Unified_2023.2_*_Lin64.bin --noexec --keep --target ~/xsetup_extracted
cd ~/xsetup_extracted

# 1) generate an auth token (prompts for your AMD account email + password)
./xsetup -b AuthTokenGen

# 2) generate a config, pick product #5 = "Lab Edition"
printf '5\n' | ./xsetup -b ConfigGen
#    then edit ~/.Xilinx/install_config.txt -> Destination=/home/james/Xilinx

# 3) headless install
./xsetup --agree XilinxEULA,3rdPartyEULA --batch Install -c ~/.Xilinx/install_config.txt
```

> **Gotcha:** the only valid `--agree` tokens are `XilinxEULA,3rdPartyEULA`.
> Adding anything else (e.g. `WebTalkTerms`) silently invalidates the agreement
> and the installer refuses to proceed.

### 2b. Two fixes so the Linux tools run under WSL

Vivado's Linux binaries assume a desktop Ubuntu; WSL is missing two things.

**(i) Locale.** `vivado_lab`/`xsdb` abort with
`locale::facet::_S_create_c_locale name not valid` because the wrapper forces
`en_US.UTF-8`, which WSL doesn't have. Repoint it at the valid `C.utf8`:

```bash
# edit /home/james/Xilinx/Vivado_Lab/2023.2/bin/rdiArgs.sh lines 37-39:
#   export LC_ALL="C.utf8"
#   export LANG="C.utf8"
#   export LANGUAGE="C"
```

**(ii) libtinfo.so.5.** The tools need ncurses5; WSL has `.so.6`. No sudo
needed — symlink it into a private dir on `LD_LIBRARY_PATH`:

```bash
mkdir -p ~/viv_compat_libs
ln -sf /lib/x86_64-linux-gnu/libtinfo.so.6 ~/viv_compat_libs/libtinfo.so.5
# then always: export LD_LIBRARY_PATH=~/viv_compat_libs:$LD_LIBRARY_PATH
```

### 2c. udev access to the cable

OpenOCD's rule already grants libusb access to the FT2232
(`/etc/udev/rules.d/60-openocd.rules`, VID:PID `0403:6010`). That same access is
what lets the Linux `hw_server` reach the cable — no extra driver needed.

---

## 3. Forward the cable into WSL

The onboard FT2232 must be attached to WSL (it works via libusb, exactly like
OpenOCD). From a Windows terminal or via `powershell.exe`:

```bash
powershell.exe -Command "usbipd list"                 # find the busid (here 1-8)
powershell.exe -Command "usbipd attach --wsl --busid 1-8"
```

Confirm it appears in WSL:

```bash
lsusb | grep 0403:6010        # -> FT2232C/D/H ...
ls /dev/ttyUSB*               # ttyUSB0 = JTAG(A), ttyUSB1 = console(B)
```

> If `usbipd` shows the device as `Shared` but not `Attached`, run the `attach`
> above. If it's bound to the usbipd stub for forwarding that's fine — but note
> the **Windows** side cannot drive JTAG while it's shared/attached (that's the
> whole reason the Windows path failed; see below).

---

## 4. Start hw_server and confirm enumeration

```bash
source /home/james/Xilinx/Vivado_Lab/2023.2/settings64.sh
export LD_LIBRARY_PATH=~/viv_compat_libs:$LD_LIBRARY_PATH
hw_server &        # listens on TCP:127.0.0.1:3121
```

Sanity-check that the Zynq is on the chain (`enum.tcl`):

```tcl
open_hw_manager
connect_hw_server -url localhost:3121
open_hw_target
puts "DEVICES: [get_hw_devices]"
close_hw_target
disconnect_hw_server
```

```bash
vivado_lab -mode batch -source enum.tcl
# Expected:
#   HW TARGETS: localhost:3121/xilinx_tcf/Digilent/003017BFAF6CA
#   HW DEVICES: arm_dap_0 xc7z020_1
```

This is the step that **never worked on Windows** but works immediately here,
because Linux `hw_server` reaches the Digilent FTDI cable over libusb.

---

## 5. Program the QSPI flash

**Board: set JP4 = JTAG**, power on (so the BootROM stays out of the way and
Vivado can init the PS cleanly).

Stage the image + FSBL into WSL and run the cfgmem flow (`program_qspi.tcl`):

```bash
mkdir -p ~/boot_arty
cp /mnt/c/Users/james/boot_arty/BOOT.bin ~/boot_arty/BOOT.bin
cp /home/james/arty_z7_walkthrough/platform/zynq_fsbl/build/fsbl.elf ~/boot_arty/fsbl.elf
```

`program_qspi.tcl`:

```tcl
open_hw_manager
connect_hw_server -url localhost:3121
open_hw_target
set dev [lindex [get_hw_devices xc7z020_1] 0]
current_hw_device $dev
refresh_hw_device -update_hw_probes false $dev

create_hw_cfgmem -hw_device $dev [lindex [get_cfgmem_parts {s25fl128s-3.3v-qspi-x4-single}] 0]
set cfg [get_property PROGRAM.HW_CFGMEM $dev]

# Zynq REQUIRES an FSBL so Vivado can init DDR + run the flash writer:
set_property PROGRAM.ZYNQ_FSBL  /home/james/boot_arty/fsbl.elf $cfg
set_property PROGRAM.FILES       [list /home/james/boot_arty/BOOT.bin] $cfg
set_property PROGRAM.ADDRESS_RANGE {use_file} $cfg
set_property PROGRAM.BLANK_CHECK 0 $cfg
set_property PROGRAM.ERASE       1 $cfg
set_property PROGRAM.CFG_PROGRAM 1 $cfg
set_property PROGRAM.VERIFY      1 $cfg
set_property PROGRAM.CHECKSUM    0 $cfg

program_hw_cfgmem -hw_cfgmem $cfg
close_hw_target
disconnect_hw_server
```

```bash
vivado_lab -mode batch -source program_qspi.tcl
```

Success looks like:

```
Downloading FSBL...  Running FSBL...  Finished running FSBL.
Performing Program Operation...
Zynq> Program Operation successful.
INFO: [Labtoolstcl 44-377] Flash programming completed successfully
```

Key facts for this board:
- QSPI part = **`s25fl128s-3.3v-qspi-x4-single`** (single Spansion S25FL128S, 3.3 V, quad).
- Zynq cfgmem programming **fails without** `PROGRAM.ZYNQ_FSBL`
  (`[Labtools 27-3203] FSBL file not found`).

---

## 6. Boot from QSPI

**Board: set JP4 = QSPI**, then **power-cycle** (or press the red PROG/PS-SRST
button). The BootROM loads `BOOT.bin` from QSPI: FSBL → bitstream → Zephyr, all
from flash. The console (`/dev/ttyUSB1`, 115200 8N1) shows:

```
*** Booting Zephyr OS build v4.4.0-... ***
Hello World2! arty_z7_20/xc7z020
arty_z7_20: LEDs now follow buttons (LD0..3 <- BTN0..3)
```

LD0–LD3 follow BTN0–BTN3, with no host attached. To go back to JTAG
development, set **JP4 = JTAG** and use `west flash`.

> A **full power-cycle re-enumerates the FT2232**, so a live `/dev/ttyUSB1`
> capture dies and the device may revert to the Windows side (re-run the
> `usbipd attach`). To re-boot while keeping the console alive, use the **red
> PS-SRST button** instead — it reboots the PS from QSPI without touching USB.

---

## Why not Windows `program_flash`?

The "normal" route (`program_flash`/`hw_server` from the Windows Vitis install)
**could not see the cable** on this machine, and it's not fixable by driver
selection:

- The onboard JTAG is an FTDI FT2232 (`0403:6010`) with a Digilent EEPROM.
- Windows `hw_server`'s Digilent/Adept plugin never enumerated it, through
  `usbipd unbind` → `install_digilent.exe` → replug → multiple driver swaps.
- The Digilent **`dmodusb`** driver ("Digilent USB Jtag Cable") is for older
  *non-FTDI* cables; the Digilent **`digiftdibus`** driver only matches
  Digilent's own VID (`1443`), not FTDI's `0403`. So no Digilent-branded driver
  claims this device, and the plain FTDI-driver + Adept-runtime path still
  enumerated nothing — the blocker is the Adept/hw_server layer itself.

Installing Vivado **in WSL** sidesteps all of it: Linux `hw_server` talks to the
cable over **libusb**, the same mechanism OpenOCD already uses successfully.

---

## Troubleshooting quick reference

| Symptom | Cause / fix |
|---------|-------------|
| `locale::facet::_S_create_c_locale name not valid` | WSL lacks `en_US.UTF-8`; patch `rdiArgs.sh` to `C.utf8` (§2b-i) |
| `librdi_commontasks.so: libtinfo.so.5: cannot open` | Symlink `libtinfo.so.5 → .so.6` on `LD_LIBRARY_PATH` (§2b-ii) |
| `[Labtools 27-3203] FSBL file not found` | Set `PROGRAM.ZYNQ_FSBL` to `fsbl.elf` (§5) |
| `HW DEVICES` empty | Cable not attached to WSL — `usbipd attach --wsl --busid 1-8` |
| installer "must accept EULA" despite `--agree` | Only `XilinxEULA,3rdPartyEULA` are valid tokens (§2a) |
| Console capture dies / device leaves WSL on reboot | Full power-cycle re-enumerates USB; re-`attach`, or use the red PS-SRST button (§6) |

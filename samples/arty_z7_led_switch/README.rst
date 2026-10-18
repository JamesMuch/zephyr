.. zephyr:code-sample:: arty_z7_led_switch
   :name: Arty Z7-20 LED / switch demo

   Drive the four PL LEDs (LD0..3) from the four PL push-buttons (BTN0..3) on
   the Digilent Arty Z7-20 (Zynq-7000 XC7Z020).

Overview
********

This sample polls the four PL push-buttons and mirrors their state onto the
four PL LEDs. LEDs and buttons are **not** on the PS MIO; they live in the PL
fabric behind two AXI GPIO controllers, so a matching PL bitstream must be
loaded before the application runs:

* LED  controller (``xlnx,xps-gpio-1.00.a``) @ ``0x41210000`` -- 4-bit output
* BTN  controller (``xlnx,xps-gpio-1.00.a``) @ ``0x41200000`` -- 4-bit input

Both are declared in ``boards/arty_z7_20.overlay``.

Building
********

.. code-block:: console

   west build -d build-led -b arty_z7_20 samples/arty_z7_led_switch

Flashing
********

.. important::

   The Arty Z7-20 has **no on-board boot flash configured for this flow** and
   ``digilent-hs1`` cannot assert SRST over JTAG. Everything the demo needs is
   *volatile* and must be reloaded over JTAG on every power cycle / PS reset:

   1. **PS init** -- DDR / clocks / MIO (``ps7_init``)
   2. **PL bitstream** -- the AXI GPIO IP (``pld load``)
   3. **PS-PL level shifters** (``ps7_post_config``)
   4. The **Zephyr ELF** in DDR at ``0x00100000``

   A bare ``west flash`` does **none** of steps 1-3 and will not light the LEDs.
   Always use the full pre-load chain below.

Start a console capture on the second FT2232 channel **before** flashing so you
catch the boot banner (channel A = JTAG = ``/dev/ttyUSB0``, claimed by OpenOCD;
channel B = console = ``/dev/ttyUSB1`` @ 115200 8N1):

.. code-block:: console

   picocom -b 115200 /dev/ttyUSB1     # terminal 1, started first

Then run the full flow (terminal 2). Adjust the bitstream path to your build:

.. code-block:: console

   west flash -d build-led \
     --cmd-pre-load "ps7_init" \
     --cmd-pre-load "adapter speed 10000" \
     --cmd-pre-load "pld load 0 /home/james/arty_z7_walkthrough/arty_z7_walkthrough.runs/impl_1/design_1_wrapper.bit" \
     --cmd-pre-load "adapter speed 1000" \
     --cmd-pre-load "ps7_post_config"

The adapter is slowed to 1 MHz for the level-shifter step and the ELF download;
10 MHz is only safe for the bitstream load while the PL is being configured.

Expected output
***************

.. code-block:: console

   *** Booting Zephyr OS build v4.4.0-... ***
   Hello World2! arty_z7_20/xc7z020
   arty_z7_20: LEDs now follow buttons (LD0..3 <- BTN0..3)

Pressing BTN0..BTN3 lights LD0..LD3.

Recovery: "it worked an hour ago and now it doesn't"
****************************************************

Because all of the above state is volatile, the demo stops the instant the
board is power-cycled, the USB cable is re-plugged, or the running image
crashes. The repo does **not** change -- this is a hardware-state problem, not a
code regression.

**Symptom A -- USB re-enumerated.** ``dmesg`` shows a ``USB disconnect`` followed
by a ``new high-speed USB device``. The board lost PS init + bitstream. Fix: just
re-run the full flash flow above.

**Symptom B -- cores wedged.** Re-running the flow fails with::

   zynq.cpu0   cortex_a   running
   zynq.cpu1   cortex_a   running
   Error: timeout waiting for DSCR bit change
   Error: Error waiting for halt

A crashed image is holding both Cortex-A9 cores and ``digilent-hs1`` has
``reset_config none``, so OpenOCD cannot reset them. JTAG itself is fine (both
TAPs still enumerate). Fix: press the **red PS-SRST / PROG button** on the board
(resets the PS only, so the FT2232 USB does *not* re-enumerate and any running
console capture survives), then re-run the full flash flow.

.. warning::

   Do **not** poke the core with OpenOCD (``halt`` / ``reg`` / ``resume``) after
   ``west flash`` has finished. With ``--file-type=elf`` the runner already does
   ``resume <entry>`` as its epilogue; a second OpenOCD session leaves the CPU in
   the wrong mode and drops it into an Abort that looks like a vector bug but is
   self-inflicted.

Persistent boot (BOOT.bin) -- survive power cycles without JTAG
**************************************************************

The JTAG flow above is volatile. To boot the demo standalone, package the same
three artifacts into a Zynq ``BOOT.bin`` that the BootROM loads from QSPI or SD.
The FSBL replaces ``ps7_init`` *and* the level-shifter enable, the bitstream
partition replaces ``pld load``, and the application partition replaces
``load_image`` + ``resume``:

==================  ======================================================  ====================
Partition           File                                                    Replaces
==================  ======================================================  ====================
1. FSBL             ``platform/zynq_fsbl/build/fsbl.elf``                    ps7_init + level shifters
2. Bitstream        ``impl_1/design_1_wrapper.bit``                         pld load 0 ...
3. Application      ``build-led/zephyr/zephyr.elf`` (load 0x100000)         load_image + resume
==================  ======================================================  ====================

.. note::

   The Xilinx FSBL data-aborts if downloaded as a bare *JTAG* ps-init helper,
   but here it runs in its designed BootROM->QSPI/SD context and is the correct
   PS-init component. Use the FSBL built from the **same Vivado export** as the
   bitstream so its embedded ``ps7_init`` matches this board's silicon revision.

Generate BOOT.bin with bootgen
==============================

Write a boot image format (BIF) file listing the partitions in order::

   //arch = zynq; split = false; format = BIN
   the_ROM_image:
   {
       [bootloader]fsbl.elf
       design_1_wrapper.bit
       zephyr.elf
   }

Then run bootgen (Vitis/Vivado). On a WSL host with only a *Windows* Vitis
install, ``bootgen`` is a Windows binary that cannot read ``/home`` paths, so
stage the inputs + BIF under ``/mnt/c/...`` (a Windows-visible folder), use
Windows-absolute paths in the BIF, and launch via ``cmd.exe``:

.. code-block:: console

   cmd.exe /c 'C:\Xilinx\Vitis\2023.2\bin\bootgen.bat -arch zynq \
       -image C:\Users\<you>\boot_arty\boot.bif \
       -o C:\Users\<you>\boot_arty\BOOT.bin -w on'

Verify the partition table (zephyr must land at load ``0x00100000`` /
exec ``0x00102b7c``)::

   cmd.exe /c 'C:\Xilinx\Vitis\2023.2\bin\bootgen.bat -arch zynq -read ...\BOOT.bin'

Deploy
======

The ``BOOT.bin`` is identical for both media; only the **JP4 boot-mode jumper**
and the programming step differ.

**microSD (simplest, reversible):**

1. Format a microSD as a single **FAT32** partition.
2. Copy ``BOOT.bin`` to the card root.
3. Set **JP4 = SD**, insert the card, power on.

**QSPI flash (onboard, no card):**

1. Set **JP4 = QSPI**.
2. Program with ``program_flash`` (Vitis) -- note this drives the FT2232 via the
   Windows ``hw_server``, which conflicts with the usbipd-to-WSL forwarding used
   by ``west flash``; detach the device from WSL first::

      program_flash -f BOOT.bin -offset 0 -flash_type qspi_single \
          -fsbl fsbl.elf -cable type xilinx_tcf url TCP:127.0.0.1:3121

To go back to JTAG development, set **JP4 = JTAG** and use ``west flash`` as
above.

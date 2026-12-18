.. zephyr:board:: arty_z7_20

Digilent Arty Z7-20
###################

Overview
********

The `Digilent Arty Z7`_ is a ready-to-use development board built around the Xilinx Zynq-7000
family, which is based on the Xilinx All Programmable System-on-Chip (AP SoC) architecture. This
architecture tightly integrates a dual-core ARM Cortex-A9 processor with Xilinx 7-series Field
Programmable Gate Array (FPGA) logic. The Arty Z7-20 variant is populated with the XC7Z020 SoC.

Hardware
********

Supported Features
==================

.. zephyr:board-supported-hw::

Programming and Debugging
*************************

The Zynq-7000 series SoC needs to be initialized prior to running a Zephyr application. This can be
achieved in a number of ways (e.g. using the Xilinx First Stage Boot Loader (FSBL), the Xilinx
Vivado generated ``ps_init.tcl`` JTAG script, Das U-Boot Secondary Program Loader (SPL), ...).

The Zynq-7000 PS must be initialized after every power-on or reset before the Zephyr image, which
runs from DDR, can execute. The default runner is ``xsdb``, which ships with AMD Vitis; add the
directory containing ``xsdb`` to ``PATH``. The board's :file:`support/xsdb.cfg` resets the system,
optionally programs a PL bitstream, initializes the PS, then loads and starts the application on
CPU 0.

Flashing with ``ps7_init.tcl``
==============================

Export ``ps7_init.tcl`` from the Vivado project of your hardware design (it is generated with the
block design output products, and is included in the exported XSA). A design that only applies the
Digilent Arty Z7-20 board preset to the Zynq PS is sufficient for applications that do not use the
PL.

Set the boot mode jumper JP4 to ``JTAG`` and power-cycle the board. In ``QSPI`` or ``SD`` boot
mode, the reset issued by :file:`support/xsdb.cfg` makes the BootROM start the boot image from that
device while the PS is being initialized over JTAG.

Open a serial terminal on the USB-UART at 115200 8N1; the console is the PS UART0. Then build and
flash the :zephyr:code-sample:`hello_world` application:

.. zephyr-app-commands::
   :zephyr-app: samples/hello_world
   :board: arty_z7_20
   :goals: build

.. code-block:: console

   west flash --param ps7_init /path/to/ps7_init.tcl

You should see the following message in the terminal:

.. code-block:: console

   *** Booting Zephyr OS vx.xx.x-xxx-gxxxxxxxxxxxx ***
   Hello World! arty_z7_20

To also program the PL, pass the bitstream of the same design with ``--bitstream design.bit``. The
PS-PL level shifters are enabled by ``ps7_post_config`` from the same ``ps7_init.tcl``.

Flashing with a boot loader ELF
===============================

Instead of ``ps7_init.tcl``, the PS can be initialized by a first-stage boot loader ELF built for
this board, such as a Xilinx FSBL or a U-Boot SPL:

.. code-block:: console

   west flash --fsbl /path/to/fsbl.elf

For more on building Das U-Boot for Xilinx Zynq-7000 series SoCs, see the `Das U-Boot Website`_ and
`Using Distro Boot With Xilinx U-Boot`_.

OpenOCD
=======

The ``openocd`` runner is also supported. :file:`support/openocd.cfg` provides a ``ps_init``
helper that runs a boot loader ELF before the application is loaded:

.. code-block:: console

   west flash --runner openocd --cmd-pre-load "ps_init /path/to/u-boot-spl.elf"

Debugging
=========

Start a debug session in XSDB. The PS is initialized the same way as for flashing:

.. code-block:: console

   west debug --param ps7_init /path/to/ps7_init.tcl

Step through the application in your debugger, and you should see the following message in the
terminal:

.. code-block:: console

   *** Booting Zephyr OS vx.x.x-xxx-gxxxxxxxxxxxx ***
   Hello World! arty_z7_20

.. _Digilent Arty Z7:
   https://digilent.com/reference/programmable-logic/arty-z7/start

.. _Das U-Boot Website:
   https://www.denx.de/wiki/U-Boot

.. _Using Distro Boot With Xilinx U-Boot:
   https://xilinx-wiki.atlassian.net/wiki/spaces/A/pages/749142017/Using+Distro+Boot+With+Xilinx+U-Boot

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

The Zynq-7000 PS must be initialized once per power-on/reset before the Zephyr image (linked to run
from DDR at ``0x0``) can execute. The board's :file:`support/` directory provides two ways to do this
over JTAG.

Initializing the PS with ``ps7_init`` (recommended)
===================================================

:file:`support/ps7_init.cfg` replays the PS initialization (PLL clocks, DDR controller and MIO) as
direct OpenOCD register writes, generated from this board's Vivado ``ps7_init.tcl`` export. No CPU
code is executed, so it cannot fault or hang the core the way running a boot loader over JTAG can,
and it requires no external build. It is sourced automatically by :file:`support/openocd.cfg`, so it
is available as the ``ps7_init`` OpenOCD command.

Ensure the board is configured for JTAG boot and turn on/reset the board (press the ``PS-SRST``
button). Then bring up the PS and load the :zephyr:code-sample:`hello_world` application in a single
step by passing ``ps7_init`` as an OpenOCD pre-load command:

.. code-block:: console

   west flash --cmd-pre-load "ps7_init"

The console UART is the PS UART0, routed to the on-board USB-UART bridge. Open a serial terminal at
115200 8N1, and you should see the following message in the terminal:

.. code-block:: console

   *** Booting Zephyr OS vx.xx.x-xxx-gxxxxxxxxxxxx ***
   Hello World! arty_z7_20

``ps7_init`` disables the MMU/caches and uses physical addressing, so it is safe to re-run: pass
``--cmd-pre-load "ps7_init"`` on every ``west flash``, including when re-flashing a board that is
still running a previously loaded image -- no PS-SRST is required between iterations.

.. note::

   :file:`ps7_init.cfg` targets silicon revision 3.0 (the production XC7Z020). On connect it prints
   the ``PSS_IDCODE`` register and the decoded silicon revision; if your part reports a different
   revision, regenerate the file from the matching ``ps7_*_init_data_x_0`` procedures in your
   ``ps7_init.tcl``.

Initializing the PS with a boot loader ELF (alternative)
========================================================

Alternatively, :file:`support/openocd.cfg` provides a ``ps_init`` helper that loads and runs a
first-stage boot loader ELF over JTAG. Use a U-Boot SPL (``u-boot-spl.elf``) or a Xilinx FSBL
(``fsbl.elf``) **built for this exact board**, so its DDR parameters match:

.. code-block:: console

   west flash --cmd-pre-load "ps_init /path/to/u-boot-spl.elf"

For more on building Das U-Boot for Xilinx Zynq-7000 series SoCs, see the `Das U-Boot Website`_ and
`Using Distro Boot With Xilinx U-Boot`_.

Debugging
=========

Initialize the PS, then start a debug session:

.. code-block:: console

   openocd -s boards/digilent/arty_z7_20/support \
       -f openocd.cfg -c "init; ps7_init; shutdown"
   west debug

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

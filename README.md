# picoupdi
A tool that programs UPDI-compatible AVR microcontrollers using a Raspberry Pi Pico.
This tool is not (yet) compatible with the Pico 2.

Prerequisites
================

* A Raspberry Pi Pico or Pico-W.
* An AVR Dx or Ex series microcontroller (DA, DB, DD, EA, EB)
* You will likely want to use a breadboard to connect them together
* Your development host needs to have Python and Pyserial installed. See: https://pypi.org/project/pyserial/

Setup
======

1. Get the picoupdi files.

2. Hold down the BOOTSEL button on the Pico while plugging it in.
    Drag and drop the picoupdi.uf2 or picoupdi-w.uf2 file (depending
    on whether you have the original Pico or the Pico-W).


Usage
========

1. Connect the AVR to the Pico. You'll need to connect the AVR's GND
    to the Pico's GND, the AVR's UPDI pin to Pico pin 20,
    and the AVR's VDD (and possibly VDDIO) pins to +3V3.
    Serial in and serial out can be used as a monitor of the AVR's
    serial input and output if desired (3.3V only!). The "Debug out"
    and "Debug in" connections can be used when debugging picoupdi.
    Picoupdi can also generate a square wave of a user-specified frequency
    from Pico pin 21.

```
                    ┌─────┐
                 ╭──┤ USB ├──╮
  Serial out<<───┤1 ╰─────╯40├───>>+5V output
   Serial in>>───┤2        39│
         GND╟────┤3    P   38├────╢GND
                 │4    I   37│
                 │5    C   36├───>>+3V3 output
                 ╎     O     ╎
   Debug out<<───┤11       30├───<<Run (reset)
    Debug in>>───┤12       29│
         GND╟────┤13       28├────╢GND
                 ╎           ╎
         GND╟────┤18       23├────╢GND
                 │19       22│
      To AVR<<───┤20       21├───>>Square wave
    UPDI pin     ╰───────────╯     output

```

2. Connect the Pico to your computer and run picoupdi.py.


Example
========

Picoupdi will try to auto-detect the serial port to use and the
model of connected AVR. If it fails to do so, these options can be
specified.

Write File
-----------

To write the binary file "main.bin" (not a .hex file!) from your host computer to the AVR:

    ```python picoupdi.pyz write main.bin```

Port
------

To specify the serial port, give the --port option. On Windows, it might look something like this:

    ```python picoupdi.pyz --port=COM4 write main.bin```

On Linux, you might have something like:

    ```python picoupdi.pyz --port=/dev/ttyACM0 write main.bin```

Chip
-------

If picoupdi fails to autodetect your AVR chip type, you can tell it what kind you have:

    ```python picoupdi.pyz --chip=avr16dd14 write main.bin```

If the AVR's signature doesn't match what picoupdi expects and you want to proceed anyway:

    ```python picoupdi.pyz --chip=avr16dd14 --ignoresig write main.bin```

Speed
------

By default, picoupdi uses fairly conservative (but slow) defaults for speed. To go faster, specify
the --updispeed option. Example:

    ```python picoupdi.pyz --updispeed=115200 write main.bin```


There are a number of command line options available; use the
--help argument to get a description of them.

# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


SDK=/usr/local/pico-sdk

#to speed up debug probe flashing, specify the debug probe's serial number here
#leave blank if unknown
#DEBUG_ADAPTER_SERIAL=
DEBUG_ADAPTER_SERIAL=-c "adapter serial $(RP_DEBUG_PROBE_SERIAL)"

#uncomment to build in debug mode
#DEBUG=-DCMAKE_BUILD_TYPE=Debug

all:
	cd build && env PICO_SDK_PATH=$(SDK) make

conf:
	mkdir -p build
	env PICO_SDK_PATH=$(SDK) cmake $(DEBUG) -S . -B build

debug:
	python doDebug.py $(DEBUG_ADAPTER_SERIAL)

#use picotool; requires stdio usb to be enabled
pflash: all
	@# -f=put pico in bootloader mode
	@# -x=reboot when done
	picotool load -f -x build/picoupdi.uf2

#use debug probe; --debug=0 reduces amount of output
dflash: all
	openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg $(DEBUG_ADAPTER_SERIAL) -c "adapter speed 5000" -c "program build/picoupdi.elf verify reset exit"

preset:
	picotool reboot -f

dreset:
	@#ref: https://stackoverflow.com/a/72774929
	openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg $(DEBUG_ADAPTER_SERIAL) -c "adapter speed 5000" -c "init; reset halt; rp2040.core1 arp_reset assert 0; rp2040.core0 arp_reset assert 0; shutdown"


clean:
	-/bin/rm -rf build

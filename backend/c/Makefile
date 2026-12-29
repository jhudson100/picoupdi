# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


SDK=/usr/local/pico-sdk

#to speed up debug probe flashing, specify the debug probe's serial number here
#leave blank if unknown
#DEBUG_ADAPTER_SERIAL=
DEBUG_ADAPTER_SERIAL=-c "adapter serial $(RP_DEBUG_PROBE_SERIAL)"

#uncomment to build in debug mode
#DEBUG=-DCMAKE_BUILD_TYPE=Debug

.PHONY: all
.PHONY: build
.PHONY: build-w
.PHONY: dist
.PHONY: conf
.PHONY: conf-w


all: build

build:
	cd build && env PICO_SDK_PATH=$(SDK) CYW43=  make

build-w:
	cd build-w && env PICO_SDK_PATH=$(SDK) CYW43=pico_cyw43_arch_none make

dist: clean
	$(MAKE) -j2 conf conf-w
	$(MAKE) -j6 build build-w
	cp build/picoupdi.uf2 ../../picoupdi-pico.uf2
	cp build-w/picoupdi.uf2 ../../picoupdi-pico_w.uf2

conf:
	mkdir -p build
	env PICO_SDK_PATH=$(SDK) CYW43= cmake -DPICO_BOARD=pico $(DEBUG) -S . -B build

conf-w:
	mkdir -p build-w
	env PICO_SDK_PATH=$(SDK) CYW43= cmake -DPICO_BOARD=pico_w $(DEBUG) -S . -B build-w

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
	-/bin/rm -rf build build-w

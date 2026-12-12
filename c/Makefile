
SDK=/usr/local/pico-sdk

#to speed up debug probe flashing, specify the debug probe's serial number here
#leave blank if unknown
#DEBUG_ADAPTER_SERIAL=
DEBUG_ADAPTER_SERIAL=-c "adapter serial $(RP_DEBUG_PROBE_SERIAL)"

all:
	cd build && env PICO_SDK_PATH=$(SDK) make

conf:
	mkdir -p build
	env PICO_SDK_PATH=$(SDK) cmake -S . -B build

#use picotool; requires stdio usb to be enabled
pflash: all
	@# -f=put pico in bootloader mode
	@# -x=reboot when done
	picotool load -f -x build/picoupdi.uf2

#use debug probe; --debug=0 reduces amount of output
dflash: all
	openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg $(DEBUG_ADAPTER_SERIAL) --debug=0 -c "adapter speed 5000" -c "program build/picoupdi.elf verify reset exit"


reset:
	picotool reboot -f

#using debug probe
flashocd: all
	openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg -c "adapter speed 5000" -c "program build/picoupdi.elf verify reset exit"

clean:
	-/bin/rm -rf build

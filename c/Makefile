
SDK=/usr/local/pico-sdk

all:
	cd build && env PICO_SDK_PATH=$(SDK) make
	
conf:
	env PICO_SDK_PATH=$(SDK) cmake -S . -B build

#requires stdio usb to be enabled
flashpicotool: all
	@# -f=put pico in bootloader mode
	@# -x=reboot when done
	build/_deps/picotool/picotool load -f -x build/picoupdi.uf2

#using debug probe
flashocd: all
	openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg -c "adapter speed 5000" -c "program build/picoupdi.elf verify reset exit"
	
clean:
	-/bin/rm -rf build
	

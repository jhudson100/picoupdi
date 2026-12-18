import subprocess
import sys

if len(sys.argv) > 1:
    DEBUG_ADAPTER_SERIAL=sys.argv[1]
else:
    DEBUG_ADAPTER_SERIAL=""

cmd = [
    "openocd",
    "-f", "interface/cmsis-dap.cfg",
    "-f", "target/rp2040.cfg"
]
if DEBUG_ADAPTER_SERIAL:
    cmd += [DEBUG_ADAPTER_SERIAL]

cmd += ["-c", "adapter speed 5000"]

P = subprocess.Popen(cmd)

P2 = subprocess.call(["gdb","build/picoupdi.elf" , "-ex", "target remote localhost:3333",
    "-ex","monitor reset init"])
P2.wait()
P.terminate()
P.wait()

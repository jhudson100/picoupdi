# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


import serial                       #type: ignore
import serial.tools.list_ports      #type: ignore
import argparse
import sys
import time
import json
import struct
import io
from typing import Any,Callable
from typing import NamedTuple
from Exceptions import ProtocolError,raiseException
import typing
if typing.TYPE_CHECKING:
    from SerialPort import SerialPort
from utils import waitUntilTrue
import chips
import log
import chips

VERSION=0x2658

SIZE_BYTE = 0b00
SIZE_WORD = 0b01
SIZE_LONG = 0b10        #three bytes

PTR_DEREF = 0b00
PTR_DEREF_POSTINC = 0b01
PTR_ITSELF = 0b10

KEY_SIZE_64_BITS = 0b00
KEY_SIZE_128_BITS = 0b01

SIB_OP_SEND_KEY = 0b0
SIB_OP_RECV_SIB = 0b1

#write these lsb first (i.e., right to left)
KEY_CHIP_ERASE    =      bytes(reversed(b"NVMErase" ))
KEY_CHIP_NVM_PROG =      bytes(reversed(b"NVMProg " ))
KEY_CHIP_USERROW_WRITE = bytes(reversed(b"NVMUS&te" ))

GUARD_TIME_128_CYCLES = 0x0
GUARD_TIME_32_CYCLES = 0x2
GUARD_TIME_16_CYCLES = 0x3
GUARD_TIME_8_CYCLES = 0x4
GUARD_TIME_4_CYCLES = 0x5
GUARD_TIME_2_CYCLES = 0x6
GUARD_TIME_OFF = 0x7

import profiling

# ~ def debug(*args:Any) -> None:
    # ~ return
    # ~ x = [str(q) for q in args]
    # ~ print(" ".join(x))

debug = log.debug

def hexStringToBytes(s:str) -> bytes:
    assert len(s) % 2 == 0
    return bytes( [ int(s[i:i+2],16) for i in range(0,len(s),2) ] )

class UpdiLink:

    def __init__(self, port: "SerialPort",
                chip: chips.Chip|None, gpio: int, updiSpeed: int, ignoreSignature:bool,
                updiTimeout:float, picoDebug: bool, guardTime:int,
                updiClock:int, sendDelay:int, disableInterbyteDelay:bool):
        self.connected=False
        self.connectCallbacks:list[Callable[["UpdiLink"],None]]=[]
        self.disconnectCallbacks:list[Callable[["UpdiLink"],None]]=[]
        self.port:SerialPort=port
        self.enableProgrammingOnConnect=True
        self.inConnect=False
        self.chip = chip
        self.updiTimeout=int(round(1000*updiTimeout))
        self.gpio=gpio
        self.updiSpeed=updiSpeed
        self.ignoreSignature = ignoreSignature
        self.picoDebug = picoDebug
        if guardTime < 0 or guardTime > 6:
            guardTime=0
        self.guardTime = guardTime
        if updiClock < 0 or updiClock > 3:
            updiClock=3
        self.updiClock = updiClock
        self.sendDelay =  sendDelay
        self.disableInterbyteDelay = disableInterbyteDelay

    def portConnected(self):
        #do anything that needs to be done when serial port is ready

        if self.picoDebug:
            self.DEBUG(1)


    def addConnectCallback(self,c:Callable[["UpdiLink"],None]) -> None:
        self.connectCallbacks.append(c)

    def addDisconnectCallback(self,c:Callable[["UpdiLink"],None]) -> None:
        self.disconnectCallbacks.append(c)

    def disconnect(self) -> None:
        if self.connected:
            self.connected=False
            for c in self.disconnectCallbacks:
                c(self)

    def connectToUPDI(self) -> None:
        if self.inConnect:
            debug("recursive call to inConnect; returning immediately")
            return

        self.inConnect=True
        try:
            #if we're already connected, do nothing
            if self.connected:
                debug("Already connected; not trying to reconnect")
                return

            remoteAlreadyConnected = self.CONNECT_UPDI()
            self.connected=True

            if remoteAlreadyConnected:
                debug("BREAK and request reset")
                self.BREAK()
                self.requestReset()

            if self.disableInterbyteDelay:
                v = self.LDCS(0x02)
                v &= ~(1<<7)
                self.STCS(0x02, v )


            #we can enable programming even if we don't
            #know which chip model we have yet.
            #We can't read sig row until NVM programming has been
            #enabled
            self.enableNVMProgramming()

            if self.chip == None:
                self.chip = chips.Chip.autodetectChip(self)

            if not self.chip.verifySignature(self):
                if self.ignoreSignature:
                    pass
                else:
                    print("Give the --ignoresig argument to ignore the signature mismatch")
                    sys.exit(1)

            #set guard time.
            #0=128 cycles, 6=2 cycles
            v = self.LDCS(0x02)
            v &= ~0b111
            v |= self.guardTime
            self.STCS(addr=0x02, value=v)

            #set updi clock
            #8MHz is supported at all voltage/temperature ranges
            #16MHz is supported at 0-50 degrees C at lower voltages
            #   or at full temperature range at 4.5V
            #32MHz is only supported at 4.5V
            v = self.LDCS(0x09)
            v &= ~0x03
            v |= self.updiClock      #0=32MHz; 1=16MHz; 2=8MHz; 3=4MHz
            self.STCS(addr=0x09, value=v)

            for c in self.connectCallbacks:
                c(self)

        finally:
            self.inConnect=False

    # ~ def UPDISPEED(self,v:int) -> None:
        # ~ self._sendCommand(f"UPDISPEED {v}")

    def GET_VERSION(self) -> int:
        r = self._sendCommand("VERSION")
        return r["version"] #type:ignore

    def CONNECT_UPDI(self) -> bool:
        debug("CONNECT_UPDI")
        J = self._sendCommand(f"CONNECT_UPDI {self.gpio} {self.updiSpeed} {self.updiTimeout} {self.sendDelay}")
        return typing.cast(bool,J["already_connected"])

    def DEBUG(self, enabled:int) -> None:
        debug(f"DEBUG {enabled}")
        self._sendCommand(f"DEBUG {enabled}")

    def BREAK(self) -> None:
        self._sendCommand("BREAK")

    def LDCS(self,addr:int) -> int:
        d = self._sendCommand(f"LDCS {addr}")
        return typing.cast(int,d["value"])

    def STCS(self,addr: int,value: int) -> None:
        self._sendCommand(f"STCS {addr} {value}")

    def STS(self, addr: int, value: int) -> None:
        st = time.time_ns()
        debug(f"sts: Store at 0x{addr:04x}: 0x{value:02x}")
        self._sendCommand(f"STS {addr} {value}")
        et = time.time_ns()
        profiling.count("STS",et-st)

    def STS_REPEAT(self, addr:int, data: bytes) -> None:
        self._sendCommand(f"REP_STS {addr} {len(data)}",sendExtra=data)

    def STS_M(self, *AV: tuple[int,int]) -> None:
        st=time.time_ns()
        cmd = f"STS_M {len(AV)}"
        for addr,value in AV:
            cmd += f" {addr} {value}"
        self._sendCommand(cmd)
        et=time.time_ns()
        profiling.count("STS_M",et-st)

    def LDS(self, addr: int) -> int:
        st = time.time_ns()
        v = self._sendCommand(f"LDS {addr}")
        et = time.time_ns()
        profiling.count("LDS",et-st)
        return typing.cast(int,v["value"])

    def ST(self,target: int, size: int, value: int) -> None:
        #Note that the size is 0, 1, or 2
        self._sendCommand(f"ST {target} {size} {value}")

    def REP_ST(self, addr: int, data: bytes|bytearray) -> None:
        self._sendCommand(f"REP_ST {addr} {len(data)}", sendExtra=data)

    def ST_REPEAT(self,data:bytes|bytearray) -> None:
        self._sendCommand(f"ST_REPEAT {len(data)}", sendExtra=data)

    def ST_RV(self,addr: int, verify: bool, data:bytes|bytearray) -> None:
        self._sendCommand(f"ST_RV {addr} {len(data)} {1 if verify else 0}", sendExtra=data)

    def LD_REPEAT(self,count:int) -> bytes:
        d = self._sendCommand(f"LD_REPEAT {count}")
        return hexStringToBytes(d["data"])

    def LDS_REPEAT(self,addr:int, count:int) -> bytes:
        d = self._sendCommand(f"REP_LDS {addr} {count}")
        return hexStringToBytes(d["data"])

    def KEY(self, key:bytes) -> None:
        tmp = " ".join([ str(q) for q in key])
        self._sendCommand(f"KEY {tmp}")

    def SIB(self) -> bytes:
        d = self._sendCommand(f"SIB")
        return hexStringToBytes(d["data"])

    def STS_W(self, toWrite:list[tuple[int,int]], toPoll:int, pollMask:int) -> None:
        cmd = f"STS_W {len(toWrite)}"
        for addr,val in toWrite:
            cmd += f" {addr} {val}"
        cmd += f" {toPoll} {pollMask}"
        self._sendCommand(cmd)

    def WAVE(self,freq:int) -> None:
        cmd = f"WAVE {freq}"
        J = self._sendCommand(cmd)
        a=J["actual"]
        if a == 0:
            print("Waveform output stopped")
        else:
            print(f"Actual wave frequency: {a:_}Hz")

    def requestResetAndDisconnect(self) -> None:
        if not self.connected:
            debug("requestResetAndDisconnect: Not connected; not doing anything")
            return
        self.requestReset()
        self.disconnect()

    def _sendCommand(self, cmd: str, sendExtra:None|bytes|bytearray = None) -> dict["str",Any]:

        st = time.time_ns()

        try:
            if cmd.split()[0] in ["VERSION", "CONNECT_UPDI", "WAVE", "DEBUG"]:
                #can issue this command even if UPDI link not established
                pass
            else:
                if not self.connected:
                    self.connectToUPDI()

            debug("--------------------top of sendCommand:",cmd)

            debug("discardInput")
            self.port.discardInput()

            debug("send newline")
            self.port.write(b"\n")
            self.waitForPrompt()

            debug("sending: ",cmd)
            self.port.write(cmd)
            self.port.write(b"\n")
            if sendExtra != None:
                self.port.write(sendExtra)

            debug("after command, wait for prompt")
            resp = self.waitForPrompt()
            resp=resp.strip()
            lines = resp.split("\n")
            while lines and lines[0].startswith("DBG>"):
                lines.pop(0)
            toDecode = "\n".join(lines).strip()
            try:
                R = json.loads(toDecode)
            except json.decoder.JSONDecodeError as e:
                print("-"*20)
                print("json decode error")
                print("RESP: ->"+resp+"<-")
                raise
            if not R["ok"]:
                raiseException(R)
            return R #type:ignore
        finally:
            profiling.count("_sendCommand", time.time_ns()-st)

    def waitForPrompt(self) -> str:
        debug("waitForPrompt")
        PROMPT="\n@@>"
        return self.waitForString(PROMPT)[:-len(PROMPT)]

    def waitForString(self,needle:str) -> str:
        debug("WAIT FOR STRING:",repr(needle))
        try:
            previousNewline=-1
            haystack=[]
            needleL = list(needle)
            while True:
                c = self.port.read(1).decode(errors="ignore")
                haystack.append(c)
                if c == '\n':
                    tmp = haystack[previousNewline+1:]
                    debug("RECEIVED:","".join(tmp))
                    previousNewline = len(haystack)-1
                if haystack[-(len(needle)):] == needleL:
                    hstr = "".join(haystack)
                    debug(f"WAIT FOR STRING found search string '{repr(needle)}'")
                    debug("    GOT:",hstr)
                    return hstr
        except Exception as e:
            debug("Exception, so far got:", "".join(haystack) )
            # ~ debug(f"waitForString: waiting for {repr(needle)}:  Got exception {e}")
            # ~ debug("Before exception: Received:",haystack)
            raise



    def setClock(self, speed: int) -> None:
        allowed = {
            4: 3, 8: 2, 16: 1, 32: 0
        }
        if speed not in allowed:
            tmp = sorted(list(allowed.keys()))
            tmp2 = ", ".join([str(q) for q in tmp])
            log.error("Bad UPDI clock speed; must be one of",tmp2)

        xx = self.LDCS(addr=0x09)

        xx &= 0b11111100
        xx |= allowed[speed]
        self.STCS(addr=0x09, value=xx)

    def requestReset(self) -> None:
        debug("requestReset")
        debug("Send 0x59 (do a reset) to UPDI ASI")
        self.STCS(addr=0x08, value=0x59)  #request reset: Set RSTREQ bit
        time.sleep(0.05)  #might not be needed
        debug("Clear reset request")
        self.STCS(addr=0x08, value=0x00)  #clear reset request
        debug("requestReset done")
        while True:
            v = self.LDCS(0x0b)
            if v & (1<<5):
                #in reset
                time.sleep(0.01)
            else:
                break

    def enableErase(self) -> None:
        #enable erase at the UPDI level

        #send both keys. Datasheet says we need to do this
        #to prevent errors from chip trying to execute
        #erased flash
        ks = self.LDCS(0x07)
        if ks & 0b00011000 == 0b00011000:
            #erase and nvmprog are both active
            debug("Erase and nvmprog are already active")
            return

        print("Before keys:",bin(ks))
        self.KEY(KEY_CHIP_ERASE)
        print("CE key:",bin(ks))
        self.KEY(KEY_CHIP_NVM_PROG)
        print("NVM key:",bin(ks))

        #Verify both bits are set
        #bit 3 = chip erase key
        #bit 4 = NVMProg key
        #bit 5 = user row key (not used right now)
        ks = self.LDCS(0x07)
        if ks & (0b00011000) != 0b00011000:
            self.requestReset()
            self.KEY(KEY_CHIP_ERASE)
            print("CE key:",bin(ks))
            self.KEY(KEY_CHIP_NVM_PROG)

        ks = self.LDCS(0x07)
        if ks & (0b00011000) != 0b00011000:
            raise ProtocolError(f"Could not enable chip erase + NVM programming: {ks:08b}")

        print("Before reset: keys=",bin(ks))
        self.requestReset()
        ks = self.LDCS(0x07)
        print("After reset: keys=",bin(ks))

        #wait for lock bits to be cleared.
        #we probably don't need to do this
        #if the chip was not locked?
        #datasheet says updi can't access bus until boot flag is 1,
        #but that flag never becomes 1
        while True:
            status = self.LDCS(0x0b)
            print("status=",bin(status))
            if (status & 1) == 0: # and (status & 0b10) == 1:
                break
            else:
                time.sleep(0.05)
        ks = self.LDCS(0x07)
        debug("Done enabling erase. Keys=",bin(ks),"status=",bin(status))


    def enableNVMProgramming(self) -> None:

        debug("enableNVMProgramming")

        #if bit 4 is 1: NVM programming has been enabled
        ks = self.LDCS(0x07)
        debug("keys=",bin(ks))
        if ks & (1<<4):
            debug("nvmprog is already active")
            return

        #debug("send key: ERASE then NVM_PROG")
        #self.KEY(KEY_CHIP_ERASE)
        #print("AFTER CE:",bin(self.LDCS(0x07)))
        self.KEY(KEY_CHIP_NVM_PROG)
        # ~ debug("AFTER NVM:",bin(self.LDCS(0x07)))

        ks = self.LDCS(0x07)
        if not (ks & (1<<4)):
            #if we didn't get nvm prog enabled,
            #reset the chip and then send the key again
            debug("Programming was not enabled")
            debug("Send break")
            self.BREAK()
            debug("reset chip")
            self.requestReset()
            debug("send key: CE then NVMPROG")
            #self.KEY(KEY_CHIP_ERASE)
            #print("AFTER CE:",bin(self.LDCS(0x07)))
            self.KEY(KEY_CHIP_NVM_PROG)
            # ~ print("AFTER NVM:",bin(self.LDCS(0x07)))
        else:
            debug("NVM programming has been enabled")

        ks = self.LDCS(0x07)
        if not (ks & (1<<4)):
            raise ProtocolError("Chip will not enter programming mode")

        debug("Chip is in programming mode")

        debug("Resetting chip")
        self.requestReset()

        time.sleep(0.001)

        #read ASI system status register and check PROGSTART bit (bit 3)
        for i in range(10):
            debug("Check PROGSTART bit")
            v = self.LDCS(0x0b)
            bootdone = v & (1<<1)
            progstart = v & (1<<3)
            resetActive = v & (1<<5)
            debug("ASI system status=",bin(v))
            if progstart and not resetActive:
                break
            else:
                debug("bootdone=",bootdone,"progstart=",progstart,"resetActive=",resetActive)
                time.sleep(0.01)
        else:
            debug("Never got to good state")
            raise TimeoutError()

        debug("//////////////Programming enabled")
        #if we get here, we've enabled programming
        return

    def disableUpdiAndDisconnect(self) -> None:
        """Disable UPDI on the AVR"""
        if not self.connected:
            raise ProtocolError("UPDI link not established")
        #set updiDisable bit in control register B
        self.STCS(addr=0x03, value=(1<<2) )
        self.disconnect()

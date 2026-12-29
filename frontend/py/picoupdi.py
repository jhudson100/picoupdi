#!/usr/bin/env python

# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


# pip install --user --upgrade pyserial

# python3 avrupdi.py write test.bin

import subprocess
import sys
import log
import Exceptions

try:
    import serial                       #type: ignore
    import serial.tools.list_ports      #type: ignore
except ImportError:
    r = input("It appears pyserial is not installed. Install it? (y/n) ")
    if r == "y":
        subprocess.check_call([
            sys.executable,"-m","pip",
            "install", "--user", "--upgrade", "pyserial"
        ])
        subprocess.call(
            [
                sys.executable, __file__
            ] + sys.argv[1:]
        )
        sys.exit(0)
    else:
        sys.exit(1)

import argparse
import sys
import time
import json
import struct
import io
from typing import Any,Callable
from typing import NamedTuple
from Exceptions import ProtocolError, UPDITimeoutError
import UpdiLink
import profiling

from SerialPort import SerialPort
from log import debug,error

import chips
import AVR16EB14
import AVR32DD20

EXPECTED_BACKEND_VERSION = 2026122800
prevLineLength=0
def printProgress(multilineOutputFormat: bool, now: int, goal: int, extraText:str="") -> None:
    global prevLineLength
    pct = round(100*now/goal)
    if multilineOutputFormat:
        print(pct,"% (",now,"of",goal,"bytes )",extraText)
    else:
        sys.stdout.write("\r")
        ostr = "["
        thermWidth = 20
        numStars = int(round(now/goal * thermWidth))
        numSpaces = thermWidth-numStars
        ostr += ("*" * numStars)
        ostr += (" " * numSpaces)
        p = f"{pct}%"
        ostr += (f"] {p:4s} ({now} of {goal} bytes) " )
        ostr += extraText
        le = len(ostr)
        while len(ostr) < prevLineLength:
            ostr += " "
        prevLineLength = le  #length of non-space characters
        sys.stdout.write(ostr)
        sys.stdout.flush()

def getErrorStatus(avrLink: UpdiLink.UpdiLink) -> int:
    #status B register
    v = avrLink.LDCS(0x01)
    return v

# ~ def enableInterbyteDelay(avrLink: UpdiLink.UpdiLink) -> None :
    # ~ v = avrLink.LDCS(0x02)
    # ~ v |= (1<<7)
    # ~ avrLink.STCS(0x02, v )


def beginFlashWrite(avrLink: UpdiLink.UpdiLink) -> None:
    avrLink.connectToUPDI()
    assert avrLink.chip != None
    #debug("beginFlashWrite")
    avrLink.enableNVMProgramming()
    avrLink.chip.beginFlashWrite(avrLink)

def storeToFlash(avrLink: UpdiLink.UpdiLink, offset:int, value:int) -> None:
    avrLink.connectToUPDI()
    assert avrLink.chip != None
    avrLink.chip.beginFlashWrite(avrLink)
    avrLink.chip.clearPageBuffer(avrLink)
    #don't erase since we only change one byte
    avrLink.chip.beginFlashPage(avrLink,False,offset)
    avrLink.chip.storeToFlash(avrLink,offset,value)
    #don't erase since we only want to change one byte
    avrLink.chip.endFlashPage(avrLink,False)
    avrLink.chip.finishFlashWrite(avrLink)



def eraseFlash(avrLink: UpdiLink.UpdiLink) -> None:
    avrLink.connectToUPDI()
    assert avrLink.chip != None
    # ~ avrLink.enableErase()
    avrLink.enableNVMProgramming()
    avrLink.chip.eraseFlash(avrLink)

def readFlash(avrLink: UpdiLink.UpdiLink, start: int, count: int) -> list[int]:
    avrLink.connectToUPDI()
    assert avrLink.chip != None
    tmp=[]
    for i in range(count):
        tmp.append(avrLink.LDS(avrLink.chip.getFlashStart()+start+i))
    return tmp

#documented in UPDI CONTROLA register
#0x0 = 128 cycles of guard time
#0x1 = 64 cycles of guard time
#...
#0x6 = 2 cycles of guard time
#0x7 = No guard time
def setGuardTime(avrLink: UpdiLink.UpdiLink,g:int) -> None:
    c = avrLink.LDCS(0x02)
    c &= ~0b111
    c |= g
    avrLink.STCS(0x02, c)

def readCompletely( fp: io.BufferedReader, count: int, notPast: int ) -> bytearray:
    """Read up to count bytes from fp, but not past file offset notPast"""
    result = bytearray()
    endOffset = min([ notPast, fp.tell() + count ] )
    count = endOffset - fp.tell()
    while count > 0:
        tmp = fp.read(count)
        if len(tmp) == 0:
            break
        result += tmp
        count -= len(tmp)
    return result


def sendFile(avrLink: UpdiLink.UpdiLink,filename: str,
    destinationOffset:int,
    skipUnchanged: bool,
    eraseBeforeWrite:bool,
    sizeLimit:int,
    sourceSkip:int,
    chipHasBeenErased: bool,
    verify: bool,
    multilineOutputFormat: bool) -> None:

    avrLink.connectToUPDI()
    assert avrLink.chip != None

    debug(f"<><>sendFile: Begin writing at most {sizeLimit} bytes at offset {destinationOffset}")

    numWritten = 0

    if chipHasBeenErased:
        debug("Chip was erased, so forcing eraseBeforeWrite to False")
        eraseBeforeWrite = False

    chip = avrLink.chip

    if 0 != destinationOffset % chip.getFlashPageSize():
        error("Destination offset must be a multiple of page size (",chip.getFlashPageSize()," bytes)")

    beginFlashWrite(avrLink)


    startTime = time.time()
    with open(filename,"rb") as fp:
        fp.seek(sourceSkip)
        dataFromFile = fp.read( sizeLimit )

    pageSize = chip.getFlashPageSize()

    numWritten=0
    numVerified=0

    for dataOffset in range(0,len(dataFromFile),pageSize):

        dataToWrite=dataFromFile[dataOffset:dataOffset+pageSize]
        targetAddress = destinationOffset + dataOffset
        assert targetAddress % pageSize == 0

        if skipUnchanged:
            if chipHasBeenErased:
                #we know flash is all 0xff's
                currentFlash = bytearray([0xff]*pageSize)
            else:
                tmp = min([pageSize, len(dataToWrite)])
                currentFlash = streamRead( avrLink,
                    tmp,
                    destinationOffset + dataOffset
                )
            changed = (currentFlash == dataToWrite)

        else:
            #treat it as always changed
            changed=True

        if not changed:
            extraText = "[Unchanged]"
        else:
            #if chip has >32KB of flash, we must map the section we want to write
            #into the chip's writeable window of addresses. This will give us a different
            #destination address than the physical address.
            addrToWrite = chip.mapFlashAddress( avrLink, targetAddress )

            #strange issue with AVR64DBxx: Writing close to RAM address 0xffff
            #(which is either flash address 0x7fff or 32K+0x7fff)
            #causes NVM controller to start giving back bogus values
            #from then on for address and status registers.
            # Workaround: stop early and use STS to do the last few bytes
            RED_ZONE_START = 0xfffc
            numInRedZone = addrToWrite + len(dataToWrite) - RED_ZONE_START
            if numInRedZone > 0:
                doNow = dataToWrite[:-numInRedZone]
                doLater = dataToWrite[-numInRedZone:]
            else:
                doNow = dataToWrite
                doLater = bytes()

            chip.beginFlashPage(avrLink,eraseBeforeWrite,targetAddress)

            st=time.time_ns()

            #a page might be > 256 bytes, so we
            #write 256 bytes at a time. We already limited
            #the size be at most one page.
            for i in range(0,len(doNow),256):
                avrLink.ST(UpdiLink.PTR_ITSELF, UpdiLink.SIZE_WORD, addrToWrite+i )
                avrLink.ST_REPEAT(doNow[i:i+256])

            for dl in range(len(doLater)):
                val = doLater[dl]
                debug(f"STS 0x{doLater[dl]} to 0x{RED_ZONE_START+dl:x}")
                avrLink.STS(RED_ZONE_START+dl, doLater[dl])

            chip.endFlashPage(avrLink,eraseBeforeWrite)

            numWritten += len(dataToWrite)
            debug("send_file: endPage done")

            #extraText="" #"[Wrote]"

            #printProgress(multilineOutputFormat, numWritten+numVerified, 2*len(dataFromFile), extraText )


            if verify:
                readbackData = streamRead(avrLink, len(dataToWrite), targetAddress)
                if readbackData != dataToWrite:
                    for e in range(len(dataToWrite)):
                        if readbackData[e] != dataToWrite[e]:
                            error(f"At target address 0x{targetAddress+e:x}: Data does not match: Read back 0x{readbackData[e]:02x} but expected 0x{dataToWrite[e]:02x}")
                            assert 0
                else:
                    debug("verify: Data matches")
                    extraText="" #"[Verified]"
            else:
                debug("Not verifying")
                extraText=""

            numVerified += len(dataToWrite)
            #end if verify
        #end if changed

        printProgress(multilineOutputFormat, numWritten, len(dataFromFile), extraText )

    if not multilineOutputFormat:
        print()


    chip.finishFlashWrite(avrLink)
    endTime = time.time()
    elapsed=endTime-startTime

    print(f"Wrote {numWritten} bytes in {endTime-startTime:.2f} seconds = "
          f"{round(numWritten*8/elapsed)} bits per second = "
          f"{round(numWritten/elapsed)} bytes per second")


def recvFile(avrLink: UpdiLink.UpdiLink,count: int, offset:int, fp: io.BufferedWriter, multilineOutputFormat:bool) -> None:

    avrLink.connectToUPDI()
    assert avrLink.chip != None

    # ~ debug("/"*20,"recvFile","/"*20)
    #write flash using st

    # ~ debug("Begin recvFile loop")
    startTime = time.time()
    i=0
    while i < count:
        addr = avrLink.chip.mapFlashAddress(avrLink,i+offset)
        avrLink.ST(UpdiLink.PTR_ITSELF, UpdiLink.SIZE_WORD, addr )
        toRead = min( [256, count-i] )
        rdata: bytes = avrLink.LD_REPEAT(count=toRead)
        fp.write(rdata)
        i += toRead
        printProgress(multilineOutputFormat, i, count )


    if not multilineOutputFormat:
        print()

    endTime = time.time()
    elapsed=endTime-startTime
    print(f"Read {count} bytes in {endTime-startTime:.2f} seconds = {round(count*8/elapsed)} bits per second")

def streamRead( avrLink: UpdiLink.UpdiLink,count:int, offset: int) -> bytearray:
    debug("streamRead: Read up to",count,"bytes starting at offset",offset)

    #bug: if we let the read get to 0xffff, the nvm controller state becomes
    #corrupted
    result = bytearray()
    while count > 0:
        tmp = streamReadOneBlock(avrLink,count,offset)
        result += tmp
        count -= len(tmp)
        offset += len(tmp)

    return result

def streamReadOneBlock(avrLink: UpdiLink.UpdiLink,count:int, offset: int) -> bytes:
    debug("streamReadOneBlock: Read up to",count,"bytes starting at offset",offset)

    toRead = min( [256, count] )

    if avrLink.chip == None:
        avrLink.connectToUPDI()
    assert avrLink.chip != None

    addr = avrLink.chip.mapFlashAddress(avrLink,offset)

    endAddr = addr + toRead - 1
    assert endAddr <= 0xffff,f"addr=0x{addr:x}, count={count}, endAddr=0x{endAddr:x}"
    if endAddr == 0xffff:
        doExtra=True
        toRead -= 1
    else:
        doExtra = False

    if addr != endAddr:
        avrLink.ST(UpdiLink.PTR_ITSELF, UpdiLink.SIZE_WORD, addr )
        rdata = avrLink.LD_REPEAT(count=toRead)
        #rdata = avrLink.LDS_REPEAT(addr,toRead)

    if doExtra:
        rdata = rdata + bytes([avrLink.LDS(endAddr)])

    debug(f"streamReadOneBlock: Got {[hex(q) for q in rdata[0:4]]}...")
    return rdata[:count]

#true if we know the chip has all 0xff's; used to
#optimize writing, especially for larger devices
chipHasBeenErased=False

def process_command(port:SerialPort, cmdlist: list[str], multilineOutputFormat: bool) -> None:

    global chipHasBeenErased

    #remove arguments from list as they are processed.
    #ignore extra arguments; leave them in the list
    port.connect()

    avrLink = port.avrLink

    cmd = cmdlist.pop(0).lower()
    # ~ debug("="*20,"command:",cmd,"="*20)
    if cmd == "break":
        port.avrLink.BREAK()
    elif cmd == "write":
        destinationOffset=0
        sourceSkip=0
        skipUnchanged=False
        eraseBeforeWrite=True
        sizeLimit=0xffffffff
        verify=True
        while True:
            filename = cmdlist.pop(0)
            if filename == ":o":
                destinationOffset = int(cmdlist.pop(0),0)
            elif filename == ":u":
                skipUnchanged = True
            elif filename == ":e":
                eraseBeforeWrite=False
            elif filename == ":z":
                sizeLimit = int(cmdlist.pop(0),0)
            elif filename == ":s":
                sourceSkip = int(cmdlist.pop(0),0)
            elif filename == ":v":
                verify=False
            else:
                break
        sendFile(port.avrLink,filename=filename,
            #noAck=False, noAckDelay=0,
            skipUnchanged=skipUnchanged,eraseBeforeWrite=eraseBeforeWrite,
            destinationOffset=destinationOffset,sizeLimit=sizeLimit,
            sourceSkip=sourceSkip,
            chipHasBeenErased=chipHasBeenErased,
            verify=verify, multilineOutputFormat=multilineOutputFormat)
        chipHasBeenErased = False
    elif cmd == "getsib":
        sib = port.avrLink.SIB()
        familyID,nvmVersion0,nvmVersion1,nvmVersion2,ocdVersion0,ocdVersion1,ocdVersion2,dbgOscFreq = struct.unpack_from("7s1x3B3B1x1B", bytes(sib) )

        #usually "AVR    ", "tinyAVR", "megaAVR", etc
        print("Family:",familyID)

        #usually P:x where x is 0, 1, 2
        tmp=""
        for x in [nvmVersion0,nvmVersion1,nvmVersion2]:
            if x >= 32 and x <= 126:
                tmp += chr(x)
            else:
                tmp += f"\\x{x:02x}"
        print(f"nvmVersion: {tmp}")


        #usually D:x where x is a number
        tmp=""
        for x in [ocdVersion0,ocdVersion1,ocdVersion2]:
            if x >= 32 and x <= 126:
                tmp += chr(x)
            else:
                tmp += f"\\x{x:02x}"
        print(f"ocdVersion: {tmp}")
        print(f"dbgOscFreq: {dbgOscFreq} = 0b{dbgOscFreq:08b}")
    elif cmd == "reset":
        port.avrLink.requestReset()
    elif cmd == "erase":
        eraseFlash(port.avrLink)
        chipHasBeenErased = True
    elif cmd == "geterrorstatus":
        print(bin(getErrorStatus(port.avrLink)))
    elif cmd == "enableprogramming":
        port.avrLink.enableNVMProgramming()
    elif cmd == "store":
        offset = int(cmdlist.pop(0),0)
        value = int(cmdlist.pop(0),0)
        storeToFlash(port.avrLink,offset,value)
        if value != 0xff:
            chipHasBeenErased = False
    elif cmd == "beginflashwrite":
        beginFlashWrite(port.avrLink)
    elif cmd == "finishflashwrite":
        assert avrLink.chip
        avrLink.chip.finishFlashWrite(port.avrLink)
    elif cmd == "setguardtime":
        g = int(cmdlist.pop(0),0)
        setGuardTime(port.avrLink,g)
    elif cmd == "print":
        count=int(cmdlist.pop(0),0)
        start=int(cmdlist.pop(0),0)
        v = readFlash(port.avrLink,start,count)
        linecount=8
        for i in range(0,len(v),linecount):
            sublist: list[int] = v[i:i+linecount]
            tl: list[str] = [f"{q:02x}" for q in sublist]
            tc: list[str] = []
            for oq in sublist:
                if oq >= 32 and oq <= 126:
                    tc.append(chr(oq))
                else:
                    tc.append(".")
            ts = " ".join(tl)
            tcs = "".join(tc)

            print(f"{start+i:6d} / 0x{start+i:05x} | {ts} | {tcs}")
    elif cmd == "wave":
        freq = int(cmdlist.pop(0),0)
        port.avrLink.WAVE(freq)
    elif cmd == "read":
        count = int(cmdlist.pop(0),0)
        offset = int(cmdlist.pop(0),0)
        filename = cmdlist.pop(0)
        with open(filename,"wb") as fp:
            recvFile(port.avrLink,count=count,fp=fp,offset=offset,multilineOutputFormat=multilineOutputFormat)
    elif cmd == "verify":
        fileSkip = 0
        flashOffset = 0
        while True:
            filename = cmdlist.pop(0)
            if filename == ":s":
                fileSkip = int(cmdlist.pop(0),0)
            elif filename == ":o":
                flashOffset = int(cmdlist.pop(0),0)
            else:
                break

        with open(filename,"rb") as fp:
            fp.seek(0,2)
            fileSize = fp.tell()
            fp.seek(fileSkip)
            verifySize = fileSize - fileSkip
            numOK=0
            numLeft = verifySize
            ok=True
            while numLeft > 0:
                inFlash = streamReadOneBlock(port.avrLink,numLeft,flashOffset)
                if len(inFlash) == 0:
                    error("Error: No data returned from flash read")
                inFile = readCompletely( fp, len(inFlash), notPast=0xffffffff )

                #we limited numLeft to file size, so we should always get
                #back len(inFlash) bytes
                assert len(inFile) == len(inFlash)

                if inFile != inFlash:
                    print("Flash does not match file",filename)
                    for i in range(len(inFlash)):
                        if inFile[i] != inFlash[i]:
                            ok=False
                            print(f"First mismatch at address {flashOffset+i} = 0x{flashOffset+i:04x}")
                            print(f"Expected: {inFile[i]:3d} = 0x{inFile[i]:02x} = 0b{inFile[i]:08b}")
                            print(f"In flash: {inFlash[i]:3d} = 0x{inFlash[i]:02x} = 0b{inFlash[i]:08b}")

                            # ~ print(f"NVM STATUS: {chip.getNVMControllerStatus(avrLink):08b}")
                            # ~ chip.writeCommandToNVMController(avrLink,0x00)
                            # ~ chip.writeCommandToNVMController(avrLink,0x01)
                            # ~ chip.writeCommandToNVMController(avrLink,0x00)
                            # ~ print(f"NVM STATUS: {chip.getNVMControllerStatus(avrLink):08b}")

                            numLeft=0
                            break
                else:
                    numLeft -= len(inFlash)
                    flashOffset += len(inFlash)
                    numOK += len(inFlash)
                    printProgress(multilineOutputFormat, numOK, verifySize," [OK] ")
                    #print( f"{round( 100 * (numOK / verifySize))}% ({numOK} of {verifySize} bytes) OK")
            print()
            if ok:
                print("Flash matches file",filename)
    else:
        raise ValueError(f"Bad command: {cmd}")


commandHelpText="""
Commands (all are case insensitive):

    erase               Erase all flash & EEPROM
    print N A           Print N bytes of flash starting at address A
    read N A F          Read N bytes of flash starting at offset A and
                        save to file F
    reset               Request AVR reset
    verify [args] F     Verify flash matches file F. Optional arguments:
                          :o OFFS   Offset in flash
                          :s NUM    Skip first NUM bytes in file
    wave f              Output square wave at frequency f on the waveform
                        pin (default: pin 16). If f is 0, stop the waveform.
    write [args] F      Write file F to flash. Optional arguments:
                          :e        Don't erase flash before writing
                          :o OFFS   Destination address (offset)
                          :s SKIP   Discard SKIP bytes from start of file
                          :u        Don't write unchanged parts of the file
                          :v        Don't verify data
                          :z SIZE   Write max of SIZE bytes from file
                        If :e is given, only the pages being written
                        are erased. If :e is omitted, no flash is erased.
                        If the erase command was given before
                        the write command, the chip is only erased once.
                        If :v is given, it is recommended to use the verify
                        command to verify the data after writing.

"""

debugcommands = """
The following are lower-level commands useful for testing and debugging.

    beginflashwrite     Begin flash write operation
    break               Send break
    enableprogramming   Enable flash programming
    finishflashwrite    End flash write operation
    getsib              Get SIB signature
    geterrorstatus      Get error status from target
    setguardtime N      Set UPDI guard time
    store A V           Store value V to flash at address A. Does not
                        erase before writing.

"""


def main() -> None:

    parser = argparse.ArgumentParser(
        #epilog=commandHelpText,
        #formatter_class=argparse.RawDescriptionHelpFormatter
        formatter_class=argparse.ArgumentDefaultsHelpFormatter
    )
    parser.add_argument("--list",action="store_true",help="List detected serial ports")
    parser.add_argument("--port",help="Name of serial port to use. Ex: COM3 or /dev/ttyACM0")
    c = ", ".join(chips.getChips())
    parser.add_argument("--chip", required=False,help=f"Chip model: One of: {c}")
    parser.add_argument("--ignoresig", required=False,action="store_true",help="Ignore signature mismatch")
    parser.add_argument("--updispeed",action="store",help="Set bit rate for UPDI communication.",default=64000)
    parser.add_argument("commands",action="store",nargs="*",help="Commands to execute; use --help-commands for more information")
    parser.add_argument("--help-debug",action="store_true",help=f"Show information about debugging and lower-level commands")
    parser.add_argument("--help-commands",action="store_true",help=f"Show information about available commands")
    parser.add_argument("--no-enable-programming", action="store_true",help="Don't enable programming mode upon UPDI connection")
    parser.add_argument("--no-disconnect", action="store_true",help="Don't reset the AVR and disconnect when done")
    parser.add_argument("--gpio", required=False,help="GPIO for UPDI",default=15)
    parser.add_argument("--timeout",action="store",help="Set timeout for communications in seconds",default=1)
    parser.add_argument("--upditimeout",action="store",help="Set timeout for UPDI response in seconds",default=0.5)
    parser.add_argument("--senddelay",action="store",help="Set delay between bytes sent in microseconds",default=25)
    parser.add_argument("--picodebug",action="store_true",help="Enable Pico debugging output (to the Pico's debug serial pins)")
    parser.add_argument("--debug",action="store_true",help="Enable Python debugging output")
    parser.add_argument("--guardtime",action="store",help="Set UPDI guard time: 0...6; higher numbers are faster; lower are more conservative",default=2)
    parser.add_argument("--multiline",action="store_true", help="Use multiline output format")
    parser.add_argument("--updiclock",action="store", help="UPDI clock: 0...3; lower numbers are faster",default=3)
    parser.add_argument("--rdelay", action="store_true", help="Enable interbyte delay on receive")

    #guardtime 6, senddelay=100, updispeed=200000: 14140bps
    #guardtime 6, senddelay=50, updispeed=200000: 16235
    #guardtime 6, senddelay=10, updispeed=200000: 17869
    #guardtime 6, senddelay=1, updispeed=200000: 18197
    #guardtime 6, senddelay=1, updispeed=200000, updiclock=2: 18180
    #guardtime 6, senddelay=1, updispeed=200000, updiclock=2, no-rdelay: 18198
    #guardtime 6, senddelay=1, updispeed=200000, updiclock=2, no verify: 26345

    #time to write then verify: 7.79 seconds
    #time to write and verify while writing: 7.882 seconds

    #defaults:
    #guardtime=6, updispeed=50000, senddelay=50: 7324 bps

    #same as defaults but updispeed=100k: 11478bps
    #same as defaults but updispeed=100k and senddelay=10: 12324bps
    #same as defaults but updispeed=200k and senddelay=?: 18217bps
    #same as defaults but updispeed=250k and senddelay=1: 19825bps
    #fails at 300k and 275k
    #defaults, senddelay=1, speed=250k, read: 64012bps
    #defaults, senddelay=1, speed=250k, no-rdelay, read: 63941bps


    args = parser.parse_args()

    if args.help_commands or args.help_debug:
        if args.help_commands:
            print(commandHelpText)
        if args.help_debug:
            print(debugcommands)
        return

    if args.list:
        SerialPort.listPorts()
        return

    if args.chip:
        if not chips.isChipNameKnown(args.chip):
            print(f"No such chip '{args.chip}'")
            print("Choose one of:", ", ".join(chips.getChips()))
            sys.exit(1)
        else:
            chip = chips.make(args.chip)
    else:
        chip = None

    if args.debug:
        log.setDebugEnable(True)

    port = SerialPort(serialTimeout=float(args.timeout))

    avrLink = UpdiLink.UpdiLink(port=port, chip=chip, gpio=int(args.gpio), updiSpeed=int(args.updispeed),
            updiTimeout=float(args.upditimeout), ignoreSignature=args.ignoresig,
            picoDebug=args.picodebug, guardTime=int(args.guardtime),
            updiClock=int(args.updiclock), sendDelay=int(args.senddelay),
            disableInterbyteDelay=not args.rdelay
    )
    port.setUpdiLink(avrLink)

    if args.port:
        port.setPortName(args.port)

    port.connect()

    avrLink.portConnected()

    backendVersion = port.avrLink.GET_VERSION()
    if backendVersion != EXPECTED_BACKEND_VERSION:
        error(f"Backend version mismatch: Expected {EXPECTED_BACKEND_VERSION:08x} but got {backendVersion:08x}")

    try:
        i=0
        commands = args.commands[:]
        while len(commands):
            process_command(port,commands,multilineOutputFormat=args.multiline)
        sys.exit(0)
    finally:
        #profiling.report()
        if 1:
            if not args.no_disconnect:
                port.avrLink.requestResetAndDisconnect()


try:
    main()
except IndexError as e:
    print("Missing argument.")
    if log.getDebugEnable():
        raise
    else:
        sys.exit(1)
except Exceptions.ProgException as e:
    print(e)
    if log.getDebugEnable():
        raise
    else:
        sys.exit(1)

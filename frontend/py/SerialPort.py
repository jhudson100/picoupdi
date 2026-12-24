# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


import serial                       #type: ignore
import serial.tools.list_ports      #type: ignore
import argparse
import sys
import time
import struct
import io
from typing import Any,Callable
from typing import NamedTuple
from log import debug
import typing
# ~ if typing.TYPE_CHECKING:
    # ~ from ATmega4808 import ATmega4808
from UpdiLink import UpdiLink
from Exceptions import ProtocolError,SerialTimeout
from chips import Chip


#dump all data to and from serial port
DEBUG=False

class SerialPort:
    def __init__(self,serialTimeout:float) -> None:
        self.portname:str|None = None
        self.port: Any|None = None
        self.serialTimeout = serialTimeout
        self.avrLink: UpdiLink

    def setUpdiLink(self,ul: UpdiLink) -> None:
        self.avrLink = ul

    def setPortName(self,name:str) -> None:
        """Set serial port name. It is an error
           if we're currently connected."""
        if self.avrLink.connected:
            raise ProtocolError("Cannot set port name while connected to Pico")
        self.portname = name

    def connect(self) -> None:

        if self.port != None:
            return

        if not self.portname:
            self.portname = SerialPort.scanForPort()

        if not self.portname:
            raise ProtocolError("No serial port specified, and could not find one with scanning")

        self.port = serial.Serial(self.portname,115200,timeout=self.serialTimeout)
        self.port.reset_input_buffer()
        self.port.reset_output_buffer()

    def discardInput(self) -> None:
        if self.port:
            x = self.port.read_all()
            debug("discardInput:",x)
            #self.port.reset_input_buffer()

    def disconnect(self) -> None:
        if self.port:
            self.avrLink.disconnect()
            self.port.close()
            self.port=None

    def write(self, data:str|bytes|bytearray) -> None:
        if not self.port:
            raise ProtocolError("Not connected")

        if DEBUG:
            print("SERIALWRITE:",repr(data))

        if type(data) == str:
            data = data.encode()
        self.port.write(data)
        self.port.flush()

    def read(self,count:int) -> bytes:
        if not self.port:
            raise ProtocolError("Not connected")
        lst=[]
        for i in range(count):
            r = self.port.read(1)

            if DEBUG:
                print("SERIALREAD:",r)

            if len(r) == 0:
                raise SerialTimeout("Timeout when reading from serial port")
            lst.append(r)
        return b"".join(lst)

    def close(self) -> None:
        if not self.port:
            return
        self.disconnect()
        self.port.close()
        self.port = None


    @staticmethod
    def listPorts() -> None:
        ports = serial.tools.list_ports.comports()
        for port in ports:
            print(port.device, f"{port.manufacturer}" if port.manufacturer else "")

    @staticmethod
    def scanForPort() -> None|str:
        ports = serial.tools.list_ports.comports()
        bestMatch=""
        bestValue=0
        for port in ports:
            value=0
            if port.serial_number and port.serial_number.startswith("UPDI0_"):
                value += 1
            if port.vid == 0x2e8a:
                value += 1
            if port.pid == 0x0009:
                value += 1
            if value > bestValue or (value == bestValue and port.device < bestMatch):
                bestMatch = port.device
                bestValue = value

        if bestValue != -1:
            return bestMatch

        return None

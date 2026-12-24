# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


from typing import Any

class ProgException(Exception):
    def __init__(self,msg:str,**kw:Any):
        self.msg=msg
        self.info={}
        for k in kw:
            self.info[k] = kw[k]
    def __repr__(self) -> str:
        ty = str(type(self))
        i1 = ty.find("'")
        i2 = ty.rfind("'")
        tname = ty[i1+1:i2]
        tmp = f"{tname}: {self.msg}"
        for k in self.info:
            x = self.info[k]
            tmp += f" {k}={repr(x)}"
        return tmp

    def __str__(self) -> str:
        return repr(self)

class PredicateTimeout(ProgException):
    def __init__(self,msg:str) -> None:
        self.msg=msg
    def __repr__(self) -> str:
        return f"Timed out waiting for predicate: {self.msg}"


class SerialTimeout(ProgException):
    def __init__(self,msg:str) -> None:
        self.msg=msg
    def __repr__(self) -> str:
        return f"Timed out waiting for serial port data: {self.msg}"


class CommandException(ProgException):
    def __init__(self,msg:str,**kw:Any) -> None:
        super().__init__(msg,**kw)

class UPDITimeoutError(CommandException):
    def __init__(self,msg:str,value:int):
        errors=[
            "No error",
            "Parity error",
            "Stop bit (frame) error",
            "Access layer timeout",
            "Start bit (clock recovery) error",
            "Unknown error",
            "Bus error",
            "Contention error"
        ]
        if value < len(errors):
            errstr = f"{errors[value]} ({value})"
        else:
            errstr = f"Invalid error code ({value})"

        super().__init__(msg,error=errstr,value=value)

P=[0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0]
def expectedParity(v:int) -> int:
    return P[v&0xf] ^ P[(v>>4)&0xf]

class ProtocolError(ProgException):
    def __init__(self,msg:str):
        super().__init__(msg)

class ParityError(CommandException):
    def __init__(self,msg:str,parity:int,firstStop:int,secondStop:int,value:int):
        super().__init__(msg=msg,parity=parity,
            firstStop=firstStop, secondStop=secondStop, value=value,
            expectedParity=expectedParity(value),
            binaryValue=f"{value:08b}")

class FrameError(CommandException):
    def __init__(self,msg:str,parity:int,firstStop:int,secondStop:int,value:int):
        super().__init__(msg=msg,parity=parity,
            firstStop=firstStop, secondStop=secondStop, value=value,
            expectedParity=expectedParity(value),
            binaryValue=f"{value:08b}")

def raiseException(J: dict[str,Any]) -> None:
    if J["type"] == 1:
        raise ParityError(msg=J["msg"], parity=J["parity"], firstStop=J["firstStop"], secondStop=J["secondStop"],value=J["value"])
    elif J["type"] == 2:
        raise FrameError(msg=J["msg"], parity=J["parity"], firstStop=J["firstStop"], secondStop=J["secondStop"], value=J["value"])
    elif J["type"] == 4:
        raise UPDITimeoutError(msg=J["msg"], value=J["value"])
    else:
        raise CommandException(**J)

# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.


from typing import Callable
import time
from Exceptions import PredicateTimeout

TIMEOUT=3.0
def waitUntilTrue(predicate: Callable[[],bool], maxTime:float|int|None=None) -> bool:
    if maxTime == None:
        deadline = time.time() + TIMEOUT
    else:
        deadline = time.time() + maxTime

    counter=0
    while True:
        if predicate():
            return True
        if time.time() >= deadline:
            if maxTime == None:
                raise PredicateTimeout("Timed out waiting for condition")
            else:
                return False
        counter+=1

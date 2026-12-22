# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.

for i in range(16):
    no=0
    for j in range(8):
        if i & (1<<j):
            no+=1

    print(no%2,end=",")

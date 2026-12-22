# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.

def pwm(f_pwm):
    clk_sys = 100_000_000
    maxwrap=65535
    while(maxwrap > 0 ):
        for divider in range(1,256):
            wrap = round(clk_sys/(f_pwm * divider) - 1)
            if wrap >= 1 and wrap <= maxwrap:
                freq = clk_sys/(divider*(wrap+1))
                error = f"{100*(freq-f_pwm)/f_pwm:.2f}%"
                return divider,wrap,f"{freq:.3f}",error
        else:
            maxwrap >>= 1
while True:
    f = float(input("?"))
    print(pwm(f))

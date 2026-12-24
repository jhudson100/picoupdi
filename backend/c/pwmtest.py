# Copyright (c) 2026 J Hudson
# See the LICENSE file for more information.

def pwm(f_pwm):
    clk_sys = 100_000_000

    w=None
    d=None
    f=None
    e=None

    #PWM clock = sys_clk / divider
    #PWM counter will increment on each PWM clock tick
    #When PWM counter reaches TOP ("wrap"), it resets to 0. Counter is 16 bits.
    #When counter reaches CMP (we configure as half of TOP), output changes
    #phase-correct mode halves the frequency

    for divider in range(1,256):
        wrap = round(clk_sys/(f_pwm * divider) - 1)
        if wrap >= 1 and wrap <= 65535:
            freq = clk_sys/(divider*(wrap+1))
            #phase correct
            freq /= 2

            error =  100*(freq-f_pwm)/f_pwm
            if e==None or error < e:
                d,w,f,e = divider,wrap,freq,error
    return d,w,f,e
    #divider,wrap,f"{freq:.3f}",error
    #return None,None,None,None

for i in range(0,100_000_000,500_000):
    if i == 0:
        continue
    _,_,_,err = pwm(i)
    if err != None and abs(err) < 10:
        print(f"{i:,} {err:.1f}%")

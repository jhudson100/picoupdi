// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once

typedef int time_t;
struct timespec{
    time_t tv_sec;
    long tv_nsec;
};

struct tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;
    int tm_year;
    int tm_wday;
    int tm_yday;
    int tm_isdst;
    long tm_gmtoff;
    const char* tm_zone;
};

struct tm* localtime_r(const time_t* t, struct tm* p);
time_t mktime(struct tm* t);

typedef int clock_t;
#define CLOCKS_PER_SEC 1'000'000

typedef int suseconds_t;

struct timeval{
    time_t tv_sec;
    suseconds_t tv_usec;
};

struct tms{
    clock_t tms_utime;
    clock_t tms_stime;
    clock_t tms_cutime;
    clock_t tms_cstime;
};

struct timezone{

};
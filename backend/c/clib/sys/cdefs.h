// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once
#define __unused __attribute__((unused))
#define __always_inline __attribute__((always_inline)) inline
#define __printflike(x,y)
#define __CONCAT_xxxx(a,b) a ## b
#define __CONCAT(a,b) __CONCAT_xxxx(a,b)
#define __packed __attribute__((packed))
#define __aligned(x) __attribute__((aligned(x)))
#define __used __attribute__((used))
#define __STRING(x) #x
#define __XSTRING(x) __STRING(x)
#define __noinline __attribute__((noinline))
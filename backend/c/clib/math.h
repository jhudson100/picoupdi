// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

#pragma once
#define HUGE_VAL (__builtin_huge_val())
#define HUGE_VALF (__builtin_huge_valf())

double atan2(double x, double y);
float atan2f(float x, float y);

double exp(double x);
float expf(float x);

double log(double x);
float logf(float x);

double sqrt(double x);
float sqrtf(float x);

double round(double x);

double log2(double x);

double exp2(double x);

double remquo(double x, double y, int* q);
float remquof(float x, float y, int* q);

double cbrt(double d);
float cbrtf(float d);

double ldexp(double x, int y);
float ldexpf(float x, int y);

double pow(double x, double y);
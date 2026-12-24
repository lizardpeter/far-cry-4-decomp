#pragma once
#include "crt.h"
CRT double pow(double x, double y);
CRT double floor(double x);
CRT double ceil(double x);
CRT double sqrt(double x);
CRT double fmod(double x, double y);
CRT double frexp(double x, int* exponent);
CRT double ldexp(double x, int exponent);
CRT double modf(double x, double* whole);
CRT double exp(double x);
CRT double log(double x);
CRT double sin(double x);
CRT double cos(double x);
CRT double tan(double x);
CRT double atan(double x);
CRT double asin(double x);
CRT double atan2(double y, double x);
CRT double sinh(double x);
CRT double cosh(double x);
CRT double tanh(double x);
CRT double log10(double x);
CRT double acos(double x);
CRT_INTRINSIC double fabs(double x) { return __builtin_fabs(x); }
#define HUGE_VAL __builtin_huge_val()

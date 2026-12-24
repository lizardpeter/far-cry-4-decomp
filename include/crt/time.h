#pragma once
#include "crt.h"
typedef long long time_t;
typedef long clock_t;
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
};
CRT struct tm* _gmtime64(const time_t* t);
#define gmtime _gmtime64
CRT struct tm* _localtime64(const time_t* t);
CRT time_t _mktime64(struct tm* t);
CRT time_t _time64(time_t* t);
CRT double _difftime64(time_t end, time_t start);
CRT clock_t clock(void);
CRT size_t strftime(char* out, size_t size, const char* format, const struct tm* t);
#define localtime _localtime64
#define mktime _mktime64
#define time _time64
#define difftime _difftime64
#define CLOCKS_PER_SEC 1000

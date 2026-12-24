#pragma once
#include "crt.h"
CRT int* _errno(void);
#define errno (*_errno())

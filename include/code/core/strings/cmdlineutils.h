// ndStringUtils::CmdLineGetParameter: a parameter's value from a command line.
#pragma once
#include "code/core/containers/string.h"

namespace ndStringUtils {
// `cmd value`, `cmd=value` or `cmd "value with spaces"`. The first place `cmd` occurs counts, even inside a longer word.
template <class T> bool CmdLineGetParameter(const char* cmdLine, const char* cmd, T& tval);
}  // namespace ndStringUtils

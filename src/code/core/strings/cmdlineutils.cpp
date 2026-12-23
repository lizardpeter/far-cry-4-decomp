// The templates of code/core/strings/cmdlineutils.h.
#include "code/core/strings/cmdlineutils.h"

namespace ndStringUtils {
static __forceinline bool FromString(const char* str, uint32& val) { return sscanf(str, "%lu", &val) == 1; }
static __forceinline bool FromString(const char* str, ndString& val) {
    val = str;
    return true;
}

// code/core/strings/cmdlineutils.h:14
template <class T> bool CmdLineGetParameter(const char* cmdLine, const char* cmd, T& tval) {
    if (!cmdLine || !cmd)
        return false;
    ndString value;
    if (!strstr(cmdLine, cmd))
        return false;
    value = strstr(cmdLine, cmd) + strlen(cmd);
    uint64 begin = value.FindFirstNotOf(" \t=", 0);
    if (begin == ndString::npos)
        return false;
    bool quoted = false;
    if (value[begin] == '"' && begin + 1 < value.Length()) {
        begin++;
        quoted = true;
    }
    value = value.Substr(begin, ndString::npos);
    uint64 end = value.FindFirstOf(quoted ? "\"" : " \t", 0);
    if (end != ndString::npos)
        value = value.Substr(0, end);
    return FromString(value.c_str(), tval);
}
template bool CmdLineGetParameter(const char*, const char*, uint32&);    // 1800F1010
template bool CmdLineGetParameter(const char*, const char*, ndString&);  // 180DAB100
}  // namespace ndStringUtils

#include "vsx8/version.h"

#ifndef VSX8_VERSION_STRING
#define VSX8_VERSION_STRING "0.2.3"
#endif

namespace vsx8 {
const char* versionString() { return VSX8_VERSION_STRING; }
}  // namespace vsx8

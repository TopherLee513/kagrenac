#pragma once

#include <iostream>

namespace kagrenac {
inline std::ostream& console_output() {
#ifdef NXDK
    // nxdk exposes diagnostic streams but has no stdout.
    return std::clog;
#else
    return std::cout;
#endif
}
}

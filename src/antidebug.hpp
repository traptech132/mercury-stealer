#pragma once
#include "common.hpp"

namespace AntiDebug {
    bool is_admin();
    bool enable_debug_privilege();
    bool is_connected();
    bool is_debugged();
    bool is_sandboxed();
    bool passes_environment_check();
}

#pragma once

#include <windows.h>

namespace charge {

inline constexpr int choices[] = {50, 60, 70, 80, 90, 100};

struct State {
    int limit = -1;  // -1 means no usable reading. Zero clears the limit.
    bool active = false;
    BYTE platform = 0;
    BYTE romId = 0;

    int selected() const {
        if (limit == 0) return 100;
        // An older explicit limit of 100 still needs a clear operation.
        return active && limit < 100 ? limit : -1;
    }
};

State readState();

// Runs on the write thread. A null result means the readback matched.
const wchar_t* apply(int percent, const State& expected);

}  // namespace charge

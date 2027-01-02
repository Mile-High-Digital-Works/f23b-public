// SPDX-License-Identifier: MIT
#pragma once
#include "MaliceLoftHook.h"

namespace f23radar {
// Track ranking entry in FA18C.dll. Fixed, reviewed prologue: no decoder and no support
// for other native builds. AlignedEntryHook does the exchange.
class RankingHook : public AlignedEntryHook {
public:
    bool prepare(uintptr_t module, void* replacementFunction) {
        static constexpr unsigned char bytes[] =
            {0x48,0x8b,0xc4,0x48,0x89,0x58,0x10,0x48,0x89,0x70,0x18};
        return AlignedEntryHook::prepare(module+rankingEntry, replacementFunction, bytes, sizeof(bytes));
    }
};
}

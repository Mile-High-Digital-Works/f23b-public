// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <cstring>
#include "NativeBuild.h"

namespace f23radar {
// FA18C.dll e8e80811...: each SA SCL press halves the SA scale; below 5 NM it wraps to 320 NM.
// Two paths store the scale. The integer path (RVA 0x545fe6) loads the wrap with `mov eax, 0x140`.
// The double path (RVA 0x4d49ba) loads 320.0 from a constant that six other sites share, and
// stores 320.0 from a `movabs` immediate. The F-23B changes only these three wrap values to 640,
// so its SA scale cycles 40, 20, 10, 5, 640, 320, ... Restoring writes back the stock bytes.
// Stock Hornets without an F-23B session never see the change.
struct SaRangePatch {
    uintptr_t rva;                  // instruction start
    unsigned char prefix[4]; size_t prefixSize;
    size_t valueOffset, valueSize;  // bytes that change inside the instruction
    unsigned char stock[8], extended[8];
};
// The three instruction addresses and the two constants are in NativeBuild.h.
// Little-endian byte of the displacement from the end of the 8-byte load to a constant.
constexpr unsigned char saRangeDisplacement(uintptr_t constant, int index) {
    return static_cast<unsigned char>(((constant - (saRangeDoubleLoad + 8)) >> (8 * index)) & 0xff);
}
#define F23B_SA_DISPLACEMENT(constant) {saRangeDisplacement(constant, 0), saRangeDisplacement(constant, 1), \
    saRangeDisplacement(constant, 2), saRangeDisplacement(constant, 3)}
inline constexpr SaRangePatch saRangePatches[3] = {
    // mov eax, 0x140 -> mov eax, 0x280
    {saRangeIntegerWrap, {0xb8}, 1, 1, 4, {0x40, 0x01, 0x00, 0x00}, {0x80, 0x02, 0x00, 0x00}},
    // movsd xmm3, [rip + disp]: the shared 320.0 -> the module's read-only 640.0
    {saRangeDoubleLoad, {0xf2, 0x0f, 0x10, 0x1d}, 4, 4, 4,
        F23B_SA_DISPLACEMENT(saRangeStockConstant), F23B_SA_DISPLACEMENT(saRangeExtendedConstant)},
    // movabs rax, 320.0 -> movabs rax, 640.0
    {saRangeDoubleStore, {0x48, 0xb8}, 2, 2, 8, {0, 0, 0, 0, 0, 0, 0x74, 0x40}, {0, 0, 0, 0, 0, 0, 0x84, 0x40}},
};
#undef F23B_SA_DISPLACEMENT
inline constexpr double saRangeStockLimit = 320.0, saRangeExtendedLimit = 640.0;

// 1 stock, 2 extended, 0 anything else. `base` is the loaded FA18C.dll image.
inline int saRangeState(const unsigned char* base) {
    double stock{}, extended{};
    std::memcpy(&stock, base + saRangeStockConstant, 8);
    std::memcpy(&extended, base + saRangeExtendedConstant, 8);
    if (stock != saRangeStockLimit || extended != saRangeExtendedLimit) return 0;
    int stockCount = 0, extendedCount = 0;
    for (const auto& p : saRangePatches) {
        if (std::memcmp(base + p.rva, p.prefix, p.prefixSize)) return 0;
        const unsigned char* value = base + p.rva + p.valueOffset;
        if (!std::memcmp(value, p.stock, p.valueSize)) ++stockCount;
        else if (!std::memcmp(value, p.extended, p.valueSize)) ++extendedCount;
        else return 0;
    }
    return stockCount == 3 ? 1 : extendedCount == 3 ? 2 : 0;
}

// Writes one value set. The caller makes the code writable and pauses other threads.
inline void saRangeWrite(unsigned char* base, bool extended) {
    for (const auto& p : saRangePatches)
        std::memcpy(base + p.rva + p.valueOffset, extended ? p.extended : p.stock, p.valueSize);
}
}

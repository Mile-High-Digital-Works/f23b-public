// SPDX-License-Identifier: MIT
// Forward installed Hornet callbacks without changing native callback bodies.
// The optional sibling weapons helper connects before aircraft initialization.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <stdexcept>
#include "names.hpp"

namespace {
constexpr auto count = std::size(names);
std::array<FARPROC, count> callbacks{};
std::once_flag initialized;

// The FM resolver runs outside DllMain, before native aircraft initialization.
// Load the optional sibling weapon connection here when entry.lua's database
// environment cannot load native libraries. Native flight callbacks stay intact.
void connect_weapons() {
    HMODULE self{};
    wchar_t module_path[32768]{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&connect_weapons), &self)
        || !GetModuleFileNameW(self, module_path, 32768)) return;
    const auto path = std::filesystem::path(module_path).parent_path() / L"F23B_Radar.dll";
    const auto library = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!library) return;
    const auto connect = reinterpret_cast<int(*)()>(GetProcAddress(library, "f23b_connect_weapons"));
    if (connect) connect();
}

void initialize() {
    wchar_t executable[2048]{};
    if (!GetModuleFileNameW(nullptr, executable, 2048)) throw std::runtime_error("DCS path unavailable");
    auto root = std::filesystem::path(executable).parent_path().parent_path();
    auto path = root / L"Mods/aircraft/FA-18C/bin/FA18C.dll";
    auto native = GetModuleHandleW(L"FA18C.dll");
    if (native) {
        wchar_t loaded[2048]{};
        GetModuleFileNameW(native, loaded, 2048);
        if (_wcsicmp(std::filesystem::weakly_canonical(path).c_str(),
                     std::filesystem::weakly_canonical(loaded).c_str()) != 0)
            throw std::runtime_error("Native Hornet module is not the installed reference");
    } else {
        native = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    }
    if (!native) throw std::runtime_error("Installed Hornet callback library unavailable");
    connect_weapons();
    for (std::size_t i = 0; i < count; ++i) {
        callbacks[i] = GetProcAddress(native, names[i]);
        if (!callbacks[i]) throw std::runtime_error("Native callback contract mismatch");
    }
}
}

extern "C" FARPROC* f23b_resolve(unsigned index) noexcept {
  try {
    std::call_once(initialized, initialize);
    if (index >= count) throw std::runtime_error("Invalid callback index");
    return &callbacks[index];
  } catch (const std::exception&) {
    RaiseException(0xE023B001, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    return nullptr;
  }
}

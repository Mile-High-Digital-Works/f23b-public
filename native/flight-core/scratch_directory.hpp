// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>

// Acquire ownership only by creating the directory. Never adopt a collision.
inline std::filesystem::path scratch_directory(const std::filesystem::path& parent,
                                               const std::string& prefix) {
    std::random_device random;
    for(int attempt=0;attempt<16;++attempt) {
        const auto path=parent/(prefix+std::to_string(random())+"-"+std::to_string(random()));
        if(std::filesystem::create_directory(path))return path;
    }
    throw std::runtime_error("cannot reserve a unique scratch directory");
}

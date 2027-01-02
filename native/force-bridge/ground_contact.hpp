// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace f23b::bridge {
// Compression can persist while the unloaded suspension extends. Keep the
// compression fallback unless fresh feedback positively identifies that tail.
class GroundContact {
    std::array<bool,3> valid_{}, loaded_{};
    std::array<double,3> previous_{};
    double supported_s_{}, unloading_s_{};
    bool was_supported_{}, unloading_{};
public:
    void sample(std::size_t wheel, double compression, double vertical_force) {
        valid_[wheel] = std::isfinite(compression) && std::isfinite(vertical_force)
                        && vertical_force >= 0;
        loaded_[wheel] = vertical_force > 0;
    }
    bool update(const std::array<double,3>& compression, double dt) {
        bool compressed = false, complete = true, supported = false, extending = false, increasing = false;
        for (std::size_t i=0; i<compression.size(); ++i) {
            if (compression[i] <= 0) continue;
            compressed = true;
            complete &= valid_[i];
            supported |= valid_[i] && loaded_[i];
            extending |= compression[i] < previous_[i];
            increasing |= compression[i] > previous_[i];
        }
        previous_ = compression;
        valid_.fill(false);
        if (!compressed) {
            *this = {};
            return false;
        }
        // Require sustained support before trusting zero load. Ground starts
        // have a short initial impact followed by a spurious unload.
        if (complete && supported) {
            if (was_supported_) supported_s_ = std::min(.15, supported_s_ + dt);
            was_supported_ = true;
            unloading_ = false;
            return true;
        }
        was_supported_ = false;
        if (!complete || supported_s_ < .15) {
            supported_s_ = 0;
            unloading_ = false;
            return true;
        }
        if (increasing || !extending) {
            unloading_ = false;
            return true;
        }
        // Start the interval at the first zero reading. A single sample
        // cannot release contact, even after a long frame.
        unloading_s_ = unloading_ ? unloading_s_ + dt : 0;
        unloading_ = true;
        return unloading_s_ < .05;
    }
};
} // namespace f23b::bridge

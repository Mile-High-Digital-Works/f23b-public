// SPDX-License-Identifier: MIT
#pragma once
#include <fitted_parameters.hpp>
#include "core.hpp"
#include "development_options.hpp"
namespace f23b::flight_core {
inline Parameters runtime_parameters=fitted_parameters();
inline DryThrustSettings runtime_dry_thrust;
}

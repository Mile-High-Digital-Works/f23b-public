// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <numbers>
#include "sdk_adapter.hpp"
#include "propulsion.hpp"
#include "steering.hpp"
#include "telemetry.hpp"
#ifdef F23B_DAMAGE_LOGGER
#include "damage_logger.hpp"
#endif
#ifdef F23B_INDEPENDENT_CORE
#include <tuple>
#include <type_traits>
#include "bridge_context.hpp"
#include "tuning_runtime.hpp"
#ifdef F23B_DEVELOPMENT_HOOKS
void load_core_tuning_at_start() {
    wchar_t path[32768]{};
    const auto override_length=GetEnvironmentVariableW(L"F23B_SAVED_GAMES",path,32768);
    if(override_length>0&&override_length<32768) {
        f23b::flight_core::load_development_tuning(std::filesystem::path(path));return;
    }
    const auto length=GetEnvironmentVariableW(L"USERPROFILE",path,32768);
    if(length>0&&length<32768)
        f23b::flight_core::load_development_tuning(std::filesystem::path(path)/L"Saved Games"/L"DCS");
}
#endif
#endif

// Only documented, typed SDK inputs are dispatched to both implementations.
// All other native callbacks remain unchanged in the compatibility experiment.
template<auto Own> struct Both;
template<class... Args, void(*Own)(Args...)>
struct Both<Own> {
    static inline void(*native)(Args...){};
    static void invoke(Args... args) {
#if defined(F23B_INDEPENDENT_CORE) && defined(F23B_DEVELOPMENT_HOOKS)
        if constexpr(sizeof...(Args)==0) {
            if constexpr(Own==&own_ed_fm_cold_start||Own==&own_ed_fm_hot_start||Own==&own_ed_fm_hot_start_in_air)
                load_core_tuning_at_start();
        }
#endif
        native(args...); Own(args...);
#ifdef F23B_INDEPENDENT_CORE
        if constexpr(std::is_same_v<decltype(Own),decltype(&own_ed_fm_set_current_state_body_axis)>) {
            if constexpr(Own==&own_ed_fm_set_current_state_body_axis)
                f23b::flight_core::sdk_pitch_rad=std::get<16>(std::tuple{args...});
        }
#endif
    }
};

namespace {
decltype(&own_ed_fm_configure) native_configure{};
decltype(&own_ed_fm_get_param) native_parameter{};
decltype(&own_ed_fm_simulate) native_simulate{};
decltype(&own_ed_fm_get_internal_fuel) native_fuel{};
decltype(&own_ed_fm_set_draw_args_v2) native_draw{};
decltype(&own_ed_fm_get_shake_amplitude) native_shake{};
std::array<float, 3> last_native_gear_draw{};
void(*native_damage)(int,double){};
void(*native_repair)(){};
double damage_bridge_time{};
void damage_callback(int element,double integrity) {
    f23b::flight_core::sdk_damage.set(element,integrity);
#ifdef F23B_DAMAGE_LOGGER
    f23b::bridge::damage::emit_and_forward(damage_bridge_time,element,integrity,native_damage);
#else
    if(native_damage)native_damage(element,integrity);
#endif
}
void repair_callback() {
    if(native_repair)native_repair();
    f23b::flight_core::sdk_damage={};
}
std::array<double, 3> contact_vertical_force{};

double ground_speed() {
    const auto& v = runtime.body.velocity_body_m_s;
    return std::hypot(v.x, v.z);
}

double parameter(unsigned index) {
    const double value = native_parameter(index);
    return index == ED_FM_SUSPENSION_0_WHEEL_YAW ? f23b::bridge::nose_wheel_yaw(value, ground_speed()) : value;
}

void configure_bridge(const char* path) {
    native_configure(path);
    own_ed_fm_configure(path);
    runtime.model = perf::Model{};
}

decltype(&own_ed_fm_suspension_feedback) native_suspension{};
void suspension_feedback(int index, const ed_fm_suspension_info* info) {
    if (info && index >= 0 && index < 3) contact_vertical_force[index] = info->acting_force[1];
    own_ed_fm_suspension_feedback(index, info);
    native_suspension(index, info);
}

void draw_native(float* arguments, std::size_t count) {
    // DCS may reuse the prior frame's array. Undo our inboard display overlay
    // before the native callback so an unwritten slot cannot become flap lift.
    const auto restore_native_flap=[&](std::size_t index,double raw,double shown) {
        if(arguments && index<count && raw!=shown && arguments[index]==static_cast<float>(shown))
            arguments[index]=static_cast<float>(raw);
    };
    restore_native_flap(9,runtime.input.flap_extension.right,runtime.last_drawn_flaps.right);
    restore_native_flap(10,runtime.input.flap_extension.left,runtime.last_drawn_flaps.left);
    native_draw(arguments, count);
    if (arguments && count > 5) last_native_gear_draw = {arguments[0], arguments[5], arguments[3]};
    // The exported nosewheel points 90 degrees left at argument +1.
    // Use the suspension's actual steering angle. The host owns free-caster motion.
    if (arguments && count > 2 && native_parameter
        && native_parameter(ED_FM_SUSPENSION_0_WHEEL_SELF_ATTITUDE) == 0.0) {
        constexpr double steering_endpoint_rad = std::numbers::pi / 2.0;
        const double yaw = parameter(ED_FM_SUSPENSION_0_WHEEL_YAW);
        if (std::isfinite(yaw)) arguments[2] = static_cast<float>(yaw / steering_endpoint_rad);
    }
    // Only the raw actuator sample drives the flap force on that side.
    // A dropped sample holds that side's last valid position until it recovers.
    const auto read_surface=[&](std::size_t index,double& position,double minimum) {
        if(arguments && index<count) {
            position=std::clamp(finite_or(arguments[index],position),minimum,1.);
            arguments[index]=static_cast<float>(position);
        }
    };
    read_surface(9,runtime.input.flap_extension.right,0.);
    read_surface(10,runtime.input.flap_extension.left,0.);
    // Preserve native leading-edge scheduling, including any negative travel.
    read_surface(13,runtime.leading_edge.right,-1.);
    read_surface(14,runtime.leading_edge.left,-1.);
    // Hornet exterior argument 21 is the deployed speedbrake fraction.
    // Read it after the native draw callback so automatic retraction also removes drag.
    constexpr std::size_t speedbrake_argument = 21;
    runtime.input.speedbrake = arguments && count > speedbrake_argument
        ? std::clamp(finite_or(arguments[speedbrake_argument]), 0.0, 1.0) : 0.0;
    if (arguments) write_control_arguments(count, [&](std::size_t index, float value) {
        arguments[index] = value;
    });
    if(arguments && count>9)runtime.last_drawn_flaps.right=arguments[9];
    if(arguments && count>10)runtime.last_drawn_flaps.left=arguments[10];
}

double shake_for_active_forces() {
    // Preserve native ground-contact feedback. In flight, buffet must follow
    // the model producing aerodynamic forces, not the unused Hornet FCS.
    return runtime.body.weight_on_wheels ? native_shake() : own_ed_fm_get_shake_amplitude();
}

void simulate_native_engines(double dt) {
    native_simulate(dt);
    runtime.internal_fuel_kg = std::max(0.0, native_fuel());
    // Scale the existing full-gear drag by the three native extension fractions.
    // A stuck leg contributes drag even if the other two have retracted.
    constexpr std::array gear_state_parameters{
        ED_FM_SUSPENSION_0_GEAR_POST_STATE,
        ED_FM_SUSPENSION_1_GEAR_POST_STATE,
        ED_FM_SUSPENSION_2_GEAR_POST_STATE
    };
    std::array<double,3> gear_positions{};
    bool valid_main_positions = true;
    for (std::size_t leg=0; leg<gear_positions.size(); ++leg) {
        const double position = native_parameter(gear_state_parameters[leg]);
        if (leg != 0 && !std::isfinite(position)) valid_main_positions = false;
        gear_positions[leg] = std::clamp(finite_or(position), 0.0, 1.0);
    }
    runtime.input.gear_extension = (gear_positions[0] + gear_positions[1] + gear_positions[2]) / 3.0;
    runtime.input.main_gear_left_minus_right = valid_main_positions ? gear_positions[1] - gear_positions[2] : 0.0;
    runtime.input.wheel_brake = native_parameter(ED_FM_SUSPENSION_1_RELATIVE_BRAKE_MOMENT) > 0.1;
    // Native engines own spool, combustion and base fuel burn. The independent
    // core supplies aerodynamics/FCS. Thrust-linked extra burn is applied below.
    runtime.input.engine_left_running = false;
    runtime.input.engine_right_running = false;
    own_ed_fm_simulate(dt);
#ifdef F23B_DEVELOPMENT_HOOKS
    const auto aerodynamic_output = runtime.output;
#endif
    std::array<double, 2> thrust{}, flow{};
    for (std::size_t i = 0; i < 2; ++i) {
        const auto base = i == 0 ? ED_FM_ENGINE_1_RPM : ED_FM_ENGINE_2_RPM;
        thrust[i] = std::max(0.0, native_parameter(base + (ED_FM_ENGINE_1_THRUST - ED_FM_ENGINE_1_RPM)));
        flow[i] = native_parameter(base + (ED_FM_ENGINE_1_FUEL_FLOW - ED_FM_ENGINE_1_RPM));
        const double related_rpm = native_parameter(base + (ED_FM_ENGINE_1_RELATED_RPM - ED_FM_ENGINE_1_RPM));
#ifdef F23B_INDEPENDENT_CORE
        const double throttle=i==0?runtime.input.throttle_left:runtime.input.throttle_right;
        auto& correction=runtime.engine_correction_throttle[i];
        correction=f23b::bridge::correction_throttle(correction,throttle,dt);
        f23b::bridge::add_native_engine(runtime.output,runtime.mass,i,thrust[i],flow[i],related_rpm,
            runtime.output.mach,f23b::flight_core::runtime_dry_thrust,correction);
#else
        f23b::bridge::add_native_engine(runtime.output,runtime.mass,i,thrust[i],flow[i],related_rpm);
#endif
    }
    double extra_flow=0.;
    for(std::size_t i=0;i<2;++i)
        extra_flow+=f23b::bridge::extra_fuel_flow(flow[i],thrust[i],runtime.output.engines[i].thrust_n,
            unlimited_fuel,f23b::flight_core::runtime_dry_thrust);
    if(extra_flow>0&&std::isfinite(dt)&&dt>0) {
        const double amount=std::min(runtime.internal_fuel_kg,extra_flow*dt);
        if(amount>0&&Both<&own_ed_fm_refueling_add_fuel>::native)
            Both<&own_ed_fm_refueling_add_fuel>::native(-amount);
        runtime.internal_fuel_kg=std::max(0.,native_fuel());
    }
    static double time = 0.0;
    time += dt;
    damage_bridge_time=time;
#ifdef F23B_DEVELOPMENT_HOOKS
    static double last = -1.0;
    if (time - last >= 0.05) {
        last = time;
        record_fit_sample(time, dt, aerodynamic_output);
        wchar_t path[2048]{};
        const auto length = GetEnvironmentVariableW(L"F23B_FORCE_BRIDGE_STATE", path, 2048);
        if (length > 0 && length < 2048) {
            std::ofstream out(std::filesystem::path(path), std::ios::app);
            out << std::setprecision(12) << time << ',' << runtime.mass.mass_kg << ','
                << native_fuel() << ',' << thrust[0] << ',' << thrust[1] << ','
                << runtime.output.engines[0].thrust_n << ',' << runtime.output.engines[1].thrust_n << ','
                << flow[0] << ',' << flow[1] << ',' << runtime.output.force_n.x << ','
                << native_parameter(ED_FM_ENGINE_1_RELATED_RPM) << ','
                << native_parameter(ED_FM_ENGINE_2_RELATED_RPM) << '\n';
        }
        const auto mechanics_length = GetEnvironmentVariableW(L"F23B_FORCE_BRIDGE_MECHANICS", path, 2048);
        if (mechanics_length > 0 && mechanics_length < 2048) {
            std::ofstream out(std::filesystem::path(path), std::ios::app);
            out << std::setprecision(12) << time << ','
                << native_parameter(ED_FM_SUSPENSION_0_GEAR_POST_STATE) << ','
                << native_parameter(ED_FM_SUSPENSION_1_GEAR_POST_STATE) << ','
                << native_parameter(ED_FM_SUSPENSION_2_GEAR_POST_STATE) << ','
                << last_native_gear_draw[0] << ',' << last_native_gear_draw[1] << ',' << last_native_gear_draw[2] << ','
                << runtime.suspension_compression[0] << ',' << runtime.suspension_compression[1] << ',' << runtime.suspension_compression[2] << ','
                << contact_vertical_force[0] << ',' << contact_vertical_force[1] << ',' << contact_vertical_force[2] << ','
                << native_parameter(ED_FM_SUSPENSION_0_WHEEL_YAW) << '\n';
        }
        const auto ground_length = GetEnvironmentVariableW(L"F23B_FORCE_BRIDGE_GROUND", path, 2048);
        if (ground_length > 0 && ground_length < 2048) {
            std::ofstream out(std::filesystem::path(path), std::ios::app);
            out << std::setprecision(12) << time << ',' << runtime.body.weight_on_wheels << ','
                << runtime.body.sideslip_rad << ',' << runtime.body.angular_rate_rad_s.y << ','
                << runtime.output.moment_n_m.y << ',' << runtime.output.force_n.x << ','
                << native_parameter(ED_FM_SUSPENSION_1_RELATIVE_BRAKE_MOMENT) << ','
                << native_parameter(ED_FM_SUSPENSION_2_RELATIVE_BRAKE_MOMENT) << ','
                << contact_vertical_force[0] << ',' << contact_vertical_force[1] << ','
                << contact_vertical_force[2] << ','
                << native_parameter(ED_FM_SUSPENSION_0_WHEEL_YAW) << ','
                << thrust[0] << ',' << thrust[1] << '\n';
        }
    }
#endif
}
}

FARPROC f23b_select_callback(const char* name, FARPROC original) {
    if(std::strcmp(name,"ed_fm_on_damage")==0&&original) {
        native_damage=reinterpret_cast<decltype(native_damage)>(original);
        return reinterpret_cast<FARPROC>(&damage_callback);
    }
    if(std::strcmp(name,"ed_fm_repair")==0&&original) {
        native_repair=reinterpret_cast<decltype(native_repair)>(original);
        return reinterpret_cast<FARPROC>(&repair_callback);
    }
    if (std::strcmp(name, "ed_fm_get_shake_amplitude") == 0) {
        native_shake = reinterpret_cast<decltype(native_shake)>(original);
        return reinterpret_cast<FARPROC>(&shake_for_active_forces);
    }
    if (std::strcmp(name, "ed_fm_configure") == 0) {
        native_configure = reinterpret_cast<decltype(native_configure)>(original);
        return reinterpret_cast<FARPROC>(&configure_bridge);
    }
    if (std::strcmp(name, "ed_fm_suspension_feedback") == 0) {
        native_suspension = reinterpret_cast<decltype(native_suspension)>(original);
        return reinterpret_cast<FARPROC>(&suspension_feedback);
    }
    if (std::strcmp(name, "ed_fm_get_param") == 0) {
        native_parameter = reinterpret_cast<decltype(native_parameter)>(original);
        return reinterpret_cast<FARPROC>(&parameter);
    }
    if (std::strcmp(name, "ed_fm_get_internal_fuel") == 0) native_fuel = reinterpret_cast<decltype(native_fuel)>(original);
    if (std::strcmp(name, "ed_fm_simulate") == 0) {
        native_simulate = reinterpret_cast<decltype(native_simulate)>(original);
        return reinterpret_cast<FARPROC>(&simulate_native_engines);
    }
    if (std::strcmp(name, "ed_fm_set_draw_args_v2") == 0) {
        native_draw = reinterpret_cast<decltype(native_draw)>(original);
        return reinterpret_cast<FARPROC>(&draw_native);
    }
#define INPUT(n) if (std::strcmp(name, #n) == 0) { \
    Both<&own_##n>::native = reinterpret_cast<decltype(&own_##n)>(original); \
    return reinterpret_cast<FARPROC>(&Both<&own_##n>::invoke); }
    INPUT(ed_fm_set_atmosphere)
    INPUT(ed_fm_set_surface)
    INPUT(ed_fm_set_current_mass_state)
    INPUT(ed_fm_set_current_state)
    INPUT(ed_fm_set_current_state_body_axis)
    INPUT(ed_fm_set_command)
    INPUT(ed_fm_set_internal_fuel)
    INPUT(ed_fm_refueling_add_fuel)
    INPUT(ed_fm_unlimited_fuel)
    INPUT(ed_fm_cold_start)
    INPUT(ed_fm_hot_start)
    INPUT(ed_fm_hot_start_in_air)
    INPUT(ed_fm_release)
#undef INPUT
#define OUTPUT(n) if (std::strcmp(name, #n) == 0) return reinterpret_cast<FARPROC>(&own_##n);
    OUTPUT(ed_fm_add_local_force)
    OUTPUT(ed_fm_add_local_moment)
#undef OUTPUT
    return original;
}

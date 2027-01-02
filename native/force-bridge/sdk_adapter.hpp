// SPDX-License-Identifier: GPL-3.0-or-later
// Project SDK adapter. Native callbacks retain engines, fuel, gear and systems.
#pragma once
#include <FM/wHumanCustomPhysicsAPI.h>
#include "../flight-core/bridge_model.hpp"
#include "../flight-core/bridge_context.hpp"
#include "ground_contact.hpp"
#include <algorithm>
#include <array>
#include <cmath>
namespace perf=f23b::performance;
namespace {
struct RuntimeState {
    perf::Model model;
    perf::Atmosphere atmosphere;
    perf::MassState mass;
    perf::BodyState body;
    perf::PilotInput input;
    f23b::flight_core::FlapTravel leading_edge;
    f23b::flight_core::FlapTravel last_drawn_flaps;
    perf::Output output;
    perf::Vec3 world_position{},world_velocity{};
    std::array<double,3> suspension_compression{};
    f23b::bridge::GroundContact contact;
    std::array<std::array<bool,2>,3> held_axis_keys{};
    // Native key releases remain due even when pedals take over adapter yaw.
    std::array<bool,2> native_pedal_keys{};
    bool speedbrake_missing{};
    double speedbrake_gap_s{};
    std::array<double,2> engine_correction_throttle{};
    double internal_fuel_kg{};
    // Left and right lever movement from held throttle keys: +1 increase, -1 decrease.
    std::array<double,2> keyboard_throttle_rate{};
    double surface_m{};
    bool altitude_valid{},surface_valid{},attitude_valid{};
};
RuntimeState runtime;
// Keep in sync with Input/F-23B/keyboard/default.lua. Silence is also normal
// for a steady axis. Only an explicit pilot command releases all three axes.
constexpr int kCenterAxesCommand=9091;
bool center_axes_pressed(float value) {return std::isfinite(value)&&value>0;}
bool unlimited_fuel{};
double finite_or(double value,double fallback=0) {return std::isfinite(value)?value:fallback;}
void reset_adapter(bool ground) {
    runtime=RuntimeState{};
    runtime.input.gear_extension=ground?1.:0.;
    runtime.body.weight_on_wheels=ground;
    runtime.suspension_compression.fill(ground?.1:0.);
    runtime.input.throttle_left=runtime.input.throttle_right=ground?0:.775;
    runtime.engine_correction_throttle.fill(runtime.input.throttle_left);
    f23b::flight_core::sdk_pitch_rad=0;
    f23b::flight_core::sdk_damage={};
}
template<class Write> void write_control_arguments(std::size_t count,Write write) {
    const auto& c=runtime.output.controls;
    f23b::flight_core::write_surface_arguments({c.pitch_command,c.roll_command,c.yaw_command},
        runtime.input.flap_extension,runtime.input.speedbrake,[&](std::size_t index,double value) {
            if(index<count)write(index,static_cast<float>(value));
        });
}
}
void own_ed_fm_set_atmosphere(double altitude,double,double sound,double density,double,double,double,double) {
    runtime.altitude_valid=std::isfinite(altitude);
    runtime.atmosphere={std::max(0.,finite_or(density,1.225)),std::max(1.,finite_or(sound,340.294)),finite_or(altitude)};
}
void own_ed_fm_set_surface(double height,double objects,unsigned,double,double,double) {
    runtime.surface_valid=std::isfinite(height)&&std::isfinite(objects);
    runtime.surface_m=std::max(height,objects);
}
void own_ed_fm_set_current_mass_state(double mass,double x,double y,double z,double ix,double iy,double iz) {
    if(std::isfinite(mass)&&mass>0)runtime.mass.mass_kg=mass;
    runtime.mass.center_of_mass_m={finite_or(x),finite_or(y),finite_or(z)};
    if(std::isfinite(ix)&&ix>0)runtime.mass.inertia_kg_m2.x=ix;
    if(std::isfinite(iy)&&iy>0)runtime.mass.inertia_kg_m2.y=iy;
    if(std::isfinite(iz)&&iz>0)runtime.mass.inertia_kg_m2.z=iz;
}
void own_ed_fm_set_current_state(double,double,double,double vx,double vy,double vz,double px,double py,double pz,
    double,double,double,double,double,double,double,double,double,double) {
    runtime.world_velocity={vx,vy,vz};runtime.world_position={px,py,pz};
}
void own_ed_fm_set_current_state_body_axis(double,double ay,double,double vx,double vy,double vz,
    double wx,double wy,double wz,double,double,double,double p,double r,double q,double,double pitch,double bank,double alpha,double beta) {
    auto& b=runtime.body;
    runtime.attitude_valid=std::isfinite(alpha)&&std::isfinite(beta)&&std::isfinite(pitch)&&std::isfinite(bank);
    b.velocity_body_m_s={vx,vy,vz};b.wind_body_m_s={wx,wy,wz};b.angular_rate_rad_s={p,r,q};
    b.angle_of_attack_rad=finite_or(alpha);b.sideslip_rad=finite_or(beta);b.roll_rad=finite_or(bank);
    f23b::flight_core::sdk_pitch_rad=finite_or(pitch);
    b.normal_load_g=finite_or(ay)/9.80665+std::cos(finite_or(pitch))*std::cos(b.roll_rad);
}
void own_ed_fm_set_command(int command,float value) {
    if(!std::isfinite(value))return;
    auto& i=runtime.input;
    if(command==kCenterAxesCommand) {
        if(center_axes_pressed(value)) {
            runtime.held_axis_keys={};
            runtime.native_pedal_keys={};
            i.pitch=i.roll=i.yaw=0.;
            i.analog_pitch=i.analog_roll=i.analog_yaw=false;
            runtime.keyboard_throttle_rate={};
        }
        return;
    }
    // SDK axis contract, confirmed by the recorded card and bridge unit test.
    double* axes[]={&i.pitch,&i.roll,&i.yaw};
    bool* analog[]={&i.analog_pitch,&i.analog_roll,&i.analog_yaw};
    if(command>=2001&&command<=2003) {
        const int a=command-2001;
        runtime.held_axis_keys[a]={};
        *axes[a]=std::clamp(double(value)*(a==2?-1:1),-1.,1.);*analog[a]=true;return;
    }
    if(command>=2004&&command<=2006) {
        const double throttle=std::clamp((1.-value)*.5,0.,1.);
        if(command!=2006){i.throttle_left=throttle;runtime.keyboard_throttle_rate[0]=0;}
        if(command!=2005){i.throttle_right=throttle;runtime.keyboard_throttle_rate[1]=0;}
        return;
    }
    // Twelve standard keyboard start/stop commands: two directions per axis.
    if(command>=193&&command<=204) {
        const int slot=command-193,axis=slot/4,direction=(slot%4)/2;
        const bool pressed=slot%2==0;
        if(axis==2)runtime.native_pedal_keys[direction]=pressed;
        auto& held=runtime.held_axis_keys[axis];
        if(held[direction]==pressed)return;
        held[direction]=pressed;
        // The last press wins. On release, restore the opposite key if held.
        const int active=pressed?direction:1-direction;
        *axes[axis]=held[active]?(active==0?-1.:1.)*(axis==2?-1.:1.):0.;
        *analog[axis]=false;return;
    }
    // Keyboard throttle: increase, decrease, stop for both levers (1032-1034),
    // the left lever (1035-1037) and the right lever (1038-1040).
    if(command>=1032&&command<=1040) {
        const int levers=(command-1032)/3,action=(command-1032)%3;
        const double rate=action==0?1.:(action==1?-1.:0.);
        if(levers!=2)runtime.keyboard_throttle_rate[0]=rate;
        if(levers!=1)runtime.keyboard_throttle_rate[1]=rate;
    }
}
void own_ed_fm_simulate(double dt) {
    // Pair this step's SDK samples here. The surface can arrive before the atmosphere.
    const double height=runtime.atmosphere.altitude_m-runtime.surface_m;
    runtime.body.altitude_agl_m=runtime.altitude_valid&&runtime.surface_valid&&runtime.attitude_valid
        ?finite_or(height):0.;
    runtime.altitude_valid=runtime.surface_valid=runtime.attitude_valid=false;
    if(!std::isfinite(dt)||dt<0){runtime.output={};return;}
    const int steps=std::max(1,static_cast<int>(std::ceil(std::min(dt,1.)/.02)));
    const double h=std::min(dt,1.)/steps;
    runtime.body.weight_on_wheels=runtime.contact.update(runtime.suspension_compression,std::min(dt,1.));
    for(int k=0;k<steps;++k) {
        const auto& rate=runtime.keyboard_throttle_rate;
        runtime.input.throttle_left=std::clamp(runtime.input.throttle_left+.2*h*rate[0],0.,1.);
        runtime.input.throttle_right=std::clamp(runtime.input.throttle_right+.2*h*rate[1],0.,1.);
        runtime.output=runtime.model.step(h,runtime.atmosphere,runtime.mass,runtime.body,runtime.input);
    }
}
void own_ed_fm_add_local_force(double& x,double& y,double& z,double& px,double& py,double& pz) {
    const auto& f=runtime.output.force_n;const auto& c=runtime.mass.center_of_mass_m;
    x=f.x;y=f.y;z=f.z;px=c.x;py=c.y;pz=c.z;
}
void own_ed_fm_add_local_moment(double& x,double& y,double& z) {
    const auto& m=runtime.output.moment_n_m;x=m.x;y=m.y;z=m.z;
}
void own_ed_fm_suspension_feedback(int index,const ed_fm_suspension_info* info) {
    if(!info||index<0||index>=3)return;
    runtime.contact.sample(index,info->struct_compression,info->acting_force[1]);
    if(std::isfinite(info->struct_compression))runtime.suspension_compression[index]=info->struct_compression;
}
void own_ed_fm_set_internal_fuel(double fuel) {runtime.internal_fuel_kg=std::max(0.,finite_or(fuel));}
void own_ed_fm_refueling_add_fuel(double fuel) {runtime.internal_fuel_kg=std::max(0.,runtime.internal_fuel_kg+finite_or(fuel));}
void own_ed_fm_unlimited_fuel(bool enabled) {unlimited_fuel=enabled;}
double own_ed_fm_get_internal_fuel() {return runtime.internal_fuel_kg;}
double own_ed_fm_get_shake_amplitude() {return runtime.output.shake_amplitude;}
void own_ed_fm_cold_start() {reset_adapter(true);}
void own_ed_fm_hot_start() {reset_adapter(true);}
void own_ed_fm_hot_start_in_air() {reset_adapter(false);}
void own_ed_fm_release() {runtime=RuntimeState{};f23b::flight_core::sdk_damage={};unlimited_fuel=false;}
void own_ed_fm_configure(const char*) {}
// Type anchors only. The selector forwards these calls to native Hornet code.
double own_ed_fm_get_param(unsigned) {return 0;}
void own_ed_fm_set_draw_args_v2(float*,std::size_t) {}

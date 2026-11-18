// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the compiled SDK callback path and the actual replacement Model.
#include "../force-bridge/bridge.cpp"
#include "core.hpp"
#include "fitted_parameters.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
namespace core=f23b::flight_core;
void check(bool ok,const char* name) {
    if(!ok) {
        std::cerr<<name<<'\n';
        std::exit(EXIT_FAILURE);
    }
}
void native_body(double,double,double,double,double,double,double,double,double,
                 double,double,double,double,double,double,double,double,double,double,double) {}
void native_start() {}
void native_simulation(double) {}
std::array<double,3> gear_positions{};
double native_value(unsigned index) {
    switch(index) {
    case ED_FM_SUSPENSION_0_GEAR_POST_STATE: return gear_positions[0];
    case ED_FM_SUSPENSION_1_GEAR_POST_STATE: return gear_positions[1];
    case ED_FM_SUSPENSION_2_GEAR_POST_STATE: return gear_positions[2];
    default: return 0.;
    }
}
double native_fuel_value() { return 1000.; }
float brake_position{};
std::array<float,2> flap_positions{};
int last_command{};
void native_command(int command,float) { last_command=command; }
void native_draw_state(float* args,std::size_t count) {
    if(args&&count>10) {
        args[9]=flap_positions[0];
        args[10]=flap_positions[1];
    }
    if(args&&count>21)args[21]=brake_position;
}
int main() {
    static_assert(std::is_same_v<decltype(&own_ed_fm_set_current_state),PFN_CURRENT_STATE>);
    static_assert(std::is_same_v<decltype(&own_ed_fm_set_current_state_body_axis),PFN_CURRENT_STATE_BODY_AXIS>);
    static_assert(std::is_same_v<decltype(&own_ed_fm_set_current_mass_state),PFN_CURRENT_MASS_STATE>);
    static_assert(std::is_same_v<decltype(&own_ed_fm_suspension_feedback),PFN_FM_SUSPENSION_FEEDBACK>);
    using Callback=decltype(&own_ed_fm_set_current_state_body_axis);
    auto body=reinterpret_cast<Callback>(f23b_select_callback("ed_fm_set_current_state_body_axis",reinterpret_cast<FARPROC>(&native_body)));
    own_ed_fm_hot_start_in_air();
    own_ed_fm_set_atmosphere(4572,258,322,0.771,57000,0,0,0);
    own_ed_fm_set_current_mass_state(19300,-.65,-.320670754,0,31087,240989,168771);
    body(0,0,0,220,-12,2,0,0,0,0,0,0,.02,.01,.03,.5,.42,.15,.055,.009);
    check(core::sdk_pitch_rad==.42,"SDK pitch callback must reach the core");
    own_ed_fm_set_command(2001,.3f);own_ed_fm_set_command(2002,-.2f);own_ed_fm_set_command(2003,.4f);
    own_ed_fm_set_command(2005,-.55f);own_ed_fm_set_command(2006,-1.f);
    check(std::abs(runtime.input.throttle_left-.775)<1e-6&&runtime.input.throttle_right==1.,"recorded MIL and AB command mapping");
    std::cout<<"SDK command signs: pitch="<<runtime.input.pitch<<" roll="<<runtime.input.roll<<" yaw="<<runtime.input.yaw<<'\n';
    check(std::abs(runtime.input.pitch-.3)<1e-6&&std::abs(runtime.input.roll+.2)<1e-6&&std::abs(runtime.input.yaw+.4)<1e-6,"SDK command polarity");
    own_ed_fm_set_command(203,1);check(runtime.input.yaw==-1,"keyboard right pedal agrees with the SDK axis sign");
    own_ed_fm_set_command(204,1);check(runtime.input.yaw==0,"keyboard pedal release");
    own_ed_fm_set_command(2003,.4f);
    runtime.input.engine_left_running=runtime.input.engine_right_running=false;
    const auto& b=runtime.body;const auto& a=runtime.atmosphere;const auto& m=runtime.mass;const auto& u=runtime.input;
    core::State state{{b.velocity_body_m_s.x,b.velocity_body_m_s.y,b.velocity_body_m_s.z},
        {b.wind_body_m_s.x,b.wind_body_m_s.y,b.wind_body_m_s.z},
        {b.angular_rate_rad_s.x,b.angular_rate_rad_s.y,b.angular_rate_rad_s.z},
        {m.inertia_kg_m2.x,m.inertia_kg_m2.y,m.inertia_kg_m2.z},a.density_kg_m3,a.speed_of_sound_m_s,
        m.mass_kg,b.angle_of_attack_rad,b.sideslip_rad,core::sdk_pitch_rad,b.roll_rad,b.normal_load_g,b.weight_on_wheels};
    const auto expected=core::evaluate(fitted_parameters(),state,{u.pitch,u.roll,u.yaw,u.speedbrake,u.gear_extension,u.flap_extension});
    const auto actual=runtime.model.step(.006,a,m,b,u);
    check(expected.valid,"candidate state must be valid");
    check(actual.force_n.x==expected.force.x&&actual.force_n.y==expected.force.y&&actual.force_n.z==expected.force.z,"bridge force matches the calibrated core");
    check(actual.moment_n_m.x==expected.moment.x&&actual.moment_n_m.y==expected.moment.y&&actual.moment_n_m.z==expected.moment.z,"bridge moment matches the calibrated core");
    check(actual.engines[0].thrust_n==0&&actual.engines[1].thrust_n==0&&actual.fuel_flow_kg_s==0,"no duplicate propulsion");
    auto with_thrust=actual;
    f23b::bridge::add_native_engine(with_thrust,m,0,10000,.1,.9);
    f23b::bridge::add_native_engine(with_thrust,m,1,10000,.1,.9);
    check(std::abs(with_thrust.force_n.x-actual.force_n.x-40000)<1e-7,"native thrust gain retained");
    check(std::abs(with_thrust.moment_n_m.z-actual.moment_n_m.z)<1e-7,"retained CG and thrust axis agree");
    perf::BodyState rest;rest.weight_on_wheels=true;rest.normal_load_g=1;
    perf::Model model;
    const auto stopped=model.step(.006,a,m,rest,u);
    check(stopped.force_n.x==0&&stopped.force_n.y==0&&stopped.force_n.z==0&&stopped.moment_n_m.x==0&&stopped.moment_n_m.y==0&&stopped.moment_n_m.z==0,"actual bridge model at rest");
    // Use the actual start callback, with an isolated profile. File changes
    // during a flight cannot change active parameters until the next start.
    const auto profile=std::filesystem::temp_directory_path()/("F23B-tuning-test-"+std::to_string(GetCurrentProcessId()));
    std::filesystem::create_directories(profile/"Config");std::filesystem::create_directories(profile/"Logs");
    SetEnvironmentVariableW(L"F23B_SAVED_GAMES",profile.c_str());
    auto start=reinterpret_cast<void(*)()>(f23b_select_callback("ed_fm_hot_start_in_air",reinterpret_cast<FARPROC>(&native_start)));
    start();const auto baseline=fitted_parameters();
    check(std::memcmp(&core::runtime_parameters,&baseline,sizeof(baseline))==0,"start without tuning is byte-identical");
    std::ofstream(profile/"Config/F23B-tuning.json")<<R"({"tau_roll":1000,"unknown":9})";
#ifdef F23B_DEVELOPMENT_HOOKS
    start();check(core::runtime_parameters.tau_roll==.4,"start applies clamped file");
    std::ofstream(profile/"Config/F23B-tuning.json")<<R"({"tau_roll":0.025})";
    runtime.model.step(.006,a,m,b,u);
    check(core::runtime_parameters.tau_roll==.4,"file is not reread in simulation");
    start();check(core::runtime_parameters.tau_roll==.025,"next aircraft start rereads file");
    std::filesystem::rename(profile/"Config/F23B-tuning.json",profile/"tested-tuning.json");
    start();check(std::memcmp(&core::runtime_parameters,&baseline,sizeof(baseline))==0,"absent file clears prior overrides");
    std::ifstream tuning_log(profile/"Logs/F23B-tuning.log");
    const std::string logged((std::istreambuf_iterator<char>(tuning_log)),std::istreambuf_iterator<char>());
    check(logged.find("ignored unknown key: unknown")!=std::string::npos&&logged.find("applied tau_roll=0.4")!=std::string::npos,"runtime override log");
    tuning_log.close();
#else
    for(const auto* name:{"ed_fm_cold_start","ed_fm_hot_start","ed_fm_hot_start_in_air"}) {
        auto release_start=reinterpret_cast<void(*)()>(f23b_select_callback(name,reinterpret_cast<FARPROC>(&native_start)));
        release_start();
        check(std::memcmp(&core::runtime_parameters,&baseline,sizeof(baseline))==0,"release start ignores tuning file");
    }
    check(!std::filesystem::exists(profile/"Logs/F23B-tuning.log"),"release starts do not write tuning logs");
#endif
    const wchar_t* recorders[]={L"F23B_FORCE_BRIDGE_FIT",L"F23B_FORCE_BRIDGE_STATE",
        L"F23B_FORCE_BRIDGE_MECHANICS",L"F23B_FORCE_BRIDGE_GROUND"};
    for(const auto* recorder:recorders)SetEnvironmentVariableW(recorder,(profile/recorder).c_str());
    f23b_select_callback("ed_fm_get_param",reinterpret_cast<FARPROC>(&native_value));
    f23b_select_callback("ed_fm_get_internal_fuel",reinterpret_cast<FARPROC>(&native_fuel_value));
    auto simulate=reinterpret_cast<void(*)(double)>(f23b_select_callback("ed_fm_simulate",reinterpret_cast<FARPROC>(&native_simulation)));
    simulate(.06);
    for(const auto* recorder:recorders) {
#ifdef F23B_DEVELOPMENT_HOOKS
        check(std::filesystem::exists(profile/recorder)&&std::filesystem::file_size(profile/recorder)>0,"development recorder writes samples");
#else
        check(!std::filesystem::exists(profile/recorder),"release ignores recorder variables");
#endif
        SetEnvironmentVariableW(recorder,nullptr);
    }
    // Exercise the resolved native draw, command and simulate callbacks together.
    start();
    runtime.atmosphere={.9,322,4572};
    runtime.body.velocity_body_m_s={180,0,0};
    auto draw=reinterpret_cast<PFN_SET_DRAW_ARGS_V2>(f23b_select_callback("ed_fm_set_draw_args_v2",
        reinterpret_cast<FARPROC>(&native_draw_state)));
    auto command=reinterpret_cast<decltype(&own_ed_fm_set_command)>(f23b_select_callback(
        "ed_fm_set_command",reinterpret_cast<FARPROC>(&native_command)));
    std::array<float,1100> args{};
    const auto force_for_brake=[&](float position) {
        brake_position=position;
        draw(args.data(),args.size());
        simulate(.01);
        return runtime.output.force_n.x;
    };
    const auto clean=force_for_brake(0);
    command(147,1);
    check(last_command==147,"legacy brake input still reaches the Hornet");
    const auto extended=force_for_brake(1);
    check(extended<clean&&args[21]==1,"native deployed brake adds drag and preserves its draw argument");
    check(force_for_brake(0)==clean,"native automatic retraction clears drag without a retract command");
    command(3035,-1);
    check(last_command==3035,"Hornet HOTAS input still reaches the native callback");
    const auto quarter=force_for_brake(.25f);
    check(std::abs(quarter-(clean+.25*(extended-clean)))<1e-8,"drag follows partial native deployment");
    command(148,1);
    simulate(.01);
    check(runtime.output.force_n.x==quarter,"a retract input does not clear drag before native movement");
    check(force_for_brake(std::numeric_limits<float>::quiet_NaN())==clean,"invalid native brake sample clears drag");
    force_for_brake(1);
    draw(args.data(),21);
    simulate(.01);
    check(runtime.output.force_n.x==clean,"short native draw buffer cannot retain stale brake drag");
    force_for_brake(1);
    start();
    simulate(.01);
    check(runtime.input.speedbrake==0,"aircraft restart clears the previous brake sample");
    runtime.atmosphere={.9,322,4572};
    runtime.body.velocity_body_m_s={180,0,0};
    const auto force_for_gear=[&](std::array<double,3> positions) {
        gear_positions=positions;
        simulate(.01);
        return runtime.output.force_n.x;
    };
    const auto gear_up=force_for_gear({0,0,0});
    const auto gear_down=force_for_gear({1,1,1});
    check(gear_down<gear_up,"fully extended gear adds drag");
    const auto gear_delta=gear_down-gear_up;
    check(std::abs(force_for_gear({0,1,1})-(gear_up+2.*gear_delta/3.))<1e-8,
          "both mains add drag when the nose gear is stuck up");
    check(std::abs(force_for_gear({1,0,0})-(gear_up+gear_delta/3.))<1e-8,
          "a nose leg stuck down adds only its share of gear drag");
    check(std::abs(force_for_gear({1,.5,1})-(gear_up+2.5*gear_delta/3.))<1e-8,
          "a main leg stuck in transit contributes partial drag");
    check(std::abs(force_for_gear({std::numeric_limits<double>::quiet_NaN(),2.,-1.})
          -(gear_up+gear_delta/3.))<1e-8,"invalid leg positions do not distort the other legs");
    command(430,1);
    check(last_command==430&&force_for_gear({0,0,1})<gear_up,
          "the retract command reaches the Hornet without removing drag from a stuck main");
    check(force_for_gear({0,0,0})==gear_up,"gear drag clears when all native legs retract");
    brake_position=0;
    const auto output_for_flaps=[&](std::array<float,2> positions) {
        flap_positions=positions;
        draw(args.data(),args.size());
        simulate(.01);
        return runtime.output;
    };
    const auto clean_flaps=output_for_flaps({0,0});
    const auto right_flap_only=output_for_flaps({1,0});
    check(right_flap_only.lift_coefficient>clean_flaps.lift_coefficient
          &&right_flap_only.drag_coefficient>clean_flaps.drag_coefficient,
          "one deployed native flap adds lift and drag");
    check(args[9]==1&&args[10]==0,"a stuck flap retains its own position in the exterior model");
    const auto left_flap_only=output_for_flaps({0,1});
    check(left_flap_only.lift_coefficient==right_flap_only.lift_coefficient
          &&left_flap_only.drag_coefficient==right_flap_only.drag_coefficient,
          "either deployed flap makes the same contribution to total lift and drag");
    const auto full_flaps=output_for_flaps({1,1});
    check(full_flaps.lift_coefficient>right_flap_only.lift_coefficient
          &&full_flaps.drag_coefficient>right_flap_only.drag_coefficient,
          "a stuck flap reduces lift and drag compared with both flaps deployed");
    const auto partial_flaps=output_for_flaps({.25f,.75f});
    check(partial_flaps.lift_coefficient==right_flap_only.lift_coefficient
          &&partial_flaps.drag_coefficient==right_flap_only.drag_coefficient,
          "actual partial flap travel reaches the force model");
    command(145,1);
    simulate(.01);
    check(last_command==145&&runtime.output.lift_coefficient==partial_flaps.lift_coefficient,
          "flap retraction input reaches the Hornet without preempting native flap travel");
    const auto invalid_flap=output_for_flaps({std::numeric_limits<float>::quiet_NaN(),2});
    check(invalid_flap.lift_coefficient==right_flap_only.lift_coefficient,
          "non-finite and out-of-range flap positions cannot corrupt lift");
    check(output_for_flaps({0,0}).lift_coefficient==clean_flaps.lift_coefficient,
          "native retraction clears the extra lift");
    SetEnvironmentVariableW(L"F23B_SAVED_GAMES",nullptr);
    std::filesystem::remove_all(profile);
    std::cout<<"NATIVE SPEEDBRAKE PASS: deployment, automatic retraction, input forwarding, invalid samples and reset\n";
    std::cout<<"NATIVE GEAR PASS: independent leg positions, drag interpolation, retraction and input forwarding\n";
    std::cout<<"NATIVE FLAPS PASS: individual draw positions, partial lift and drag, and input forwarding\n";
    std::cout<<"INDEPENDENT BRIDGE PASS: SDK state/control mapping, exact force/moment, native propulsion, rest output\n";
}

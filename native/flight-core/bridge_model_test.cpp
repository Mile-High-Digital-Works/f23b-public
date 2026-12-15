// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the compiled SDK callback path and the actual replacement Model.
#include "../force-bridge/bridge.cpp"
#include "core.hpp"
#include <fitted_parameters.hpp>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <type_traits>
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
double fuel_remaining=1000.;
double native_fuel_value() { return fuel_remaining; }
void native_fuel_delta(double amount) { fuel_remaining+=amount; }
void native_unlimited(bool) {}
double steady_engine_value(unsigned index) {
    switch (index) {
    case ED_FM_ENGINE_1_THRUST: case ED_FM_ENGINE_2_THRUST: return 10000.;
    case ED_FM_ENGINE_1_FUEL_FLOW: case ED_FM_ENGINE_2_FUEL_FLOW: return 1.;
    case ED_FM_ENGINE_1_RELATED_RPM: case ED_FM_ENGINE_2_RELATED_RPM: return .9;
    default: return native_value(index);
    }
}
float brake_position{};
std::array<float,2> flap_positions{};
bool write_native_flaps=true;
int last_command{};
void native_command(int command,float) { last_command=command; }
void native_draw_state(float* args,std::size_t count) {
    if(write_native_flaps&&args&&count>10) {
        args[9]=flap_positions[0];
        args[10]=flap_positions[1];
    }
    if(args&&count>21)args[21]=brake_position;
}
void check_keyboard_throttle() {
    const auto command=reinterpret_cast<decltype(&own_ed_fm_set_command)>(
        f23b_select_callback("ed_fm_set_command",reinterpret_cast<FARPROC>(&native_command)));
    const auto simulate=reinterpret_cast<decltype(&own_ed_fm_simulate)>(
        f23b_select_callback("ed_fm_simulate",reinterpret_cast<FARPROC>(&native_simulation)));
    f23b_select_callback("ed_fm_get_param",reinterpret_cast<FARPROC>(&native_value));
    f23b_select_callback("ed_fm_get_internal_fuel",reinterpret_cast<FARPROC>(&native_fuel_value));
    const auto positions=[](double left,double right) {
        return std::abs(runtime.input.throttle_left-left)<1e-10 &&
               std::abs(runtime.input.throttle_right-right)<1e-10;
    };
    own_ed_fm_hot_start_in_air();
    command(2005,.5f); command(2006,-.5f);
    command(1032,1); simulate(.25);
    check(positions(.30,.80),"common increase must retain split throttle positions");
    command(1034,1); simulate(.25);
    check(positions(.30,.80),"releasing the key must stop both throttles");
    command(1033,1); simulate(.5);
    check(positions(.20,.70),"common decrease must retain split throttle positions");
    command(2005,1); command(2006,-1);
    command(1032,1); simulate(.25);
    check(positions(.05,1.),"one throttle at maximum must not stop the other increasing");
    command(1033,1); simulate(.5);
    check(positions(0.,.90),"one throttle at idle must not stop the other decreasing");
    command(2004,0); simulate(.25);
    check(positions(.50,.50),"common analog input must stop keyboard motion");
    command(1032,1); simulate(.5);
    check(positions(.60,.60),"matched throttles keep the existing keyboard rate");
}
void check_keyboard_reversals() {
    const auto command=reinterpret_cast<decltype(&own_ed_fm_set_command)>(
        f23b_select_callback("ed_fm_set_command",reinterpret_cast<FARPROC>(&native_command)));
    const std::array axes{&runtime.input.pitch,&runtime.input.roll,&runtime.input.yaw};
    const std::array analog{&runtime.input.analog_pitch,&runtime.input.analog_roll,&runtime.input.analog_yaw};
    for(int axis=0;axis<3;++axis) {
        const int first=193+4*axis;
        for(int direction : {0,1}) {
            const int down=first+2*direction;
            const int opposite=first+2*(1-direction);
            const double sign=(direction==0?-1.:1.)*(axis==2?-1.:1.);
            own_ed_fm_hot_start_in_air();
            command(down,1);command(opposite,1);
            check(*axes[axis]==-sign,"last keyboard direction pressed owns the axis");
            command(down,1);
            check(*axes[axis]==-sign,"a repeated start must not retake the axis");
            command(down+1,1);
            check(*axes[axis]==-sign,"releasing the first key must preserve the held opposite key");
            command(opposite+1,1);
            check(*axes[axis]==0,"releasing both keys must center the axis");
            command(down,1);command(opposite,1);command(opposite+1,1);
            check(*axes[axis]==sign,"releasing the last key pressed must restore the first held key");
            command(2001+axis,.25f);command(down+1,1);
            check(*analog[axis]&&*axes[axis]==(axis==2?-.25:.25),"a stale key release must preserve the analog input");
            command(down,1);own_ed_fm_hot_start_in_air();command(opposite,1);command(opposite+1,1);
            check(*axes[axis]==0,"air-start must clear held keys");
        }
    }
}
void check_ground_effect() {
    own_ed_fm_hot_start_in_air();
    constexpr double ft=.3048,deg=3.141592653589793/180,alpha=11*deg;
    constexpr double speed=150/core::knots_per_m_s;
    const double nan=std::numeric_limits<double>::quiet_NaN();
    runtime.input.gear_extension=1;
    runtime.input.flap_extension=2./3;
    const auto run=[&](double altitude,double terrain,double objects,bool reversed=false,double bank=0.) {
        const auto air=[&]{own_ed_fm_set_atmosphere(altitude,288,340,1.225,101325,0,0,0);};
        if(!reversed)air();
        own_ed_fm_set_surface(terrain,objects,0,0,1,0);
        if(reversed)air();
        own_ed_fm_set_current_state_body_axis(0,0,0,speed*std::cos(alpha),-speed*std::sin(alpha),0,
            0,0,0,0,0,0,0,0,0,0,8*deg,bank,alpha,0);
        own_ed_fm_simulate(.006);
        return runtime.output;
    };
    const auto high=run(15000*ft,0,0);
    const auto drag=high.drag_coefficient;
    check(drag>0 && run(35000*ft,0,0).drag_coefficient==drag,"no ground effect at altitude");
    const auto low=run(16*ft,0,0);
    const auto p=fitted_parameters();
    const double induced=core::sample(p.induced_k,high.mach)*high.lift_coefficient*high.lift_coefficient;
    check(low.lift_coefficient==high.lift_coefficient && low.moment_n_m.z==high.moment_n_m.z
          && low.drag_coefficient>0 && drag-low.drag_coefficient>.049*induced
          && drag-low.drag_coefficient<=.05*induced,"flare reduces only bounded induced drag");
    check(std::abs(run(700+16*ft,690,700,true).drag_coefficient-low.drag_coefficient)<1e-12,
          "pair terrain, object and atmosphere samples in either order");
    own_ed_fm_simulate(.006);
    check(runtime.output.drag_coefficient==drag,"no stale surface across steps");
    for(double h : {nan,std::numeric_limits<double>::infinity(),-1.,0.,10*ft,47*ft})
        check(run(h,0,0).drag_coefficient==drag,"invalid, contact and out-of-range heights preserve free air");
    check(run(16*ft,nan,0).drag_coefficient==drag && run(16*ft,0,nan).drag_coefficient==drag
          && run(16*ft,0,0,false,nan).drag_coefficient==drag
          && run(16*ft,0,0,false,30*deg).drag_coefficient==drag,"invalid inputs and steep bank suppress relief");
    double last=drag;
    for(int i=470;i>=100;--i) {
        const auto d=run(i*.1*ft,0,0).drag_coefficient;
        check(d<=drag && d>=drag-.05*induced && std::abs(d-last)<.0013*induced,
              "smooth drag through flare and contact taper");
        check(i>=160 ? d<=last : d>=last,"single maximum close to the flare endpoint");
        last=d;
    }
    ed_fm_suspension_info contact{};
    contact.struct_compression=.03;
    own_ed_fm_suspension_feedback(1,&contact);
    check(run(16*ft,0,0).drag_coefficient==drag,"contact retains the ground model");
    std::cout<<std::setprecision(12)<<"150 KIAS flare Cd "<<drag<<" to "<<low.drag_coefficient
        <<", CL "<<low.lift_coefficient<<", induced relief % "<<100*(drag-low.drag_coefficient)/induced<<'\n';
    own_ed_fm_hot_start_in_air();
}
int main() {
    check_ground_effect();
    check_keyboard_throttle();
    check_keyboard_reversals();
    static_assert(std::is_same_v<decltype(&own_ed_fm_set_current_state),PFN_CURRENT_STATE>);
    static_assert(std::is_same_v<decltype(&own_ed_fm_set_current_state_body_axis),PFN_CURRENT_STATE_BODY_AXIS>);
    static_assert(std::is_same_v<decltype(&own_ed_fm_set_current_mass_state),PFN_CURRENT_MASS_STATE>);
    static_assert(std::is_same_v<decltype(&own_ed_fm_suspension_feedback),PFN_FM_SUSPENSION_FEEDBACK>);
    using Callback=decltype(&own_ed_fm_set_current_state_body_axis);
    auto body=reinterpret_cast<Callback>(f23b_select_callback("ed_fm_set_current_state_body_axis",reinterpret_cast<FARPROC>(&native_body)));
    own_ed_fm_hot_start_in_air();
    own_ed_fm_set_atmosphere(4572,258,322,0.771,57000,0,0,0);
    own_ed_fm_set_current_mass_state(19300,-.65,-.320670754,0,31087,240989,168771);
    const auto send_pitch=[&](double pitch) {
        body(0,0,0,220,-12,2,0,0,0,0,0,0,.02,.01,.03,.5,pitch,.15,.055,.009);
    };
    const double infinity=std::numeric_limits<double>::infinity();
    for(double invalid : {std::numeric_limits<double>::quiet_NaN(),infinity,-infinity}) {
        send_pitch(.42);
        send_pitch(invalid);
        check(core::sdk_pitch_rad==0.,"nonfinite SDK pitch must fall back to zero");
    }
    send_pitch(.42);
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
    perf::PilotInput visual_input;
    visual_input.pitch=1.;
    model.reset();
    const auto one_step=model.step(.05,a,m,rest,visual_input).controls.pitch_command;
    model.reset();
    double shown=0.;
    for(int frame=0;frame<5;++frame) {
        const double next=model.step(.01,a,m,rest,visual_input).controls.pitch_command;
        check(next>shown && next-shown<=.040000001,"pitch hinges move progressively at the retained slew rate");
        shown=next;
    }
    check(std::abs(one_step-shown)<1e-12,"pitch hinge timing is independent of draw frame rate");
    visual_input.pitch=-1.;
    check(std::abs(model.step(.01,a,m,rest,visual_input).controls.pitch_command-(shown-.04))<1e-12,
          "a reversal continues from the current surface position");
    // Identical five-percent input with no initial rotation, followed by the
    // same centered stick in an established right roll. Test the flown Model.
    const auto roll_surface=[&](double kias,double stick,double roll_rate) {
        perf::PilotInput input;input.roll=stick;
        perf::BodyState level;level.velocity_body_m_s.x=kias/core::knots_per_m_s;
        level.angular_rate_rad_s.x=roll_rate;
        model.reset();
        return model.step(.25,perf::Atmosphere{},m,level,input).controls.roll_command;
    };
    const double slow=roll_surface(150,.05,0),fast=roll_surface(450,.05,0);
    check(slow>fast && fast>0,"an identical small roll onset needs more hinge travel at low speed");
    check(roll_surface(250,0,.12)<0,"centered stick drives opposite travel to arrest a right roll");
    check(std::abs(roll_surface(250,0,.12)+roll_surface(250,0,-.12))<1e-12,"roll arrest mirrors");
    check(roll_surface(250,0,0)==0,"settled wings keep neutral roll travel");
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
    runtime.output.controls={};
    const auto extended=force_for_brake(1);
    check(extended<clean&&args[21]==1,"native deployed brake adds drag and preserves its draw argument");
    check(args[9]==1&&args[10]==1&&args[11]>.77f&&args[11]<.79f&&args[12]==args[11],
          "deployed brake lowers both inner panels and raises both outer panels");
    write_native_flaps=false;
    for(int frame=0;frame<3;++frame) {
        check(force_for_brake(1)==extended && runtime.input.flap_extension.mean()==0,
              "a reused draw buffer cannot feed visual braking into flap forces");
    }
    check(force_for_brake(0)==clean,"native automatic retraction clears drag without a retract command");
    check(args[9]==0&&args[10]==0,"brake retraction restores the individual raw flap positions");
    write_native_flaps=true;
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
    const auto check_mirrored_gear=[&](double travel) {
        force_for_gear({0,0,0});
        const auto clean=runtime.output;
        force_for_gear({travel,0,0});
        const auto nose=runtime.output;
        force_for_gear({0,travel,0});
        const auto left=runtime.output;
        force_for_gear({0,0,travel});
        const auto right=runtime.output;
        // Isolate the existing one-leg drag using the equal-drag, centreline nose case.
        const double expected_yaw=(clean.force_n.x-nose.force_n.x)*2.2179285;
        const double expected_roll=(nose.force_n.y-clean.force_n.y)*2.2179285;
        check(expected_yaw>0 && std::abs(left.moment_n_m.y-nose.moment_n_m.y-expected_yaw)<1e-7
              && std::abs(right.moment_n_m.y-nose.moment_n_m.y+expected_yaw)<1e-7,
              "extra main gear drag yaws toward the extended side");
        check(std::abs(left.moment_n_m.x-nose.moment_n_m.x-expected_roll)<1e-7
              && std::abs(right.moment_n_m.x-nose.moment_n_m.x+expected_roll)<1e-7
              && left.moment_n_m.z==nose.moment_n_m.z && right.moment_n_m.z==nose.moment_n_m.z,
              "off-axis gear drag acts at the measured lateral axle position");
        for(const auto& result:{left,right}) {
            check(result.force_n.x==nose.force_n.x && result.force_n.y==nose.force_n.y
                  && result.force_n.z==nose.force_n.z,"applying one leg's drag at its axle preserves net force");
        }
        force_for_gear({0,.5*travel,.5*travel});
        check(runtime.output.moment_n_m.x==nose.moment_n_m.x && runtime.output.moment_n_m.y==nose.moment_n_m.y,
              "equal main positions cancel the gear moment");
    };
    check_mirrored_gear(1.);
    force_for_gear({.75,.5,.5});
    const auto equal_mains=runtime.output;
    for(const auto& dropped: {std::array{.75,std::numeric_limits<double>::quiet_NaN(),1.},
                              std::array{.75,1.,std::numeric_limits<double>::infinity()}}) {
        force_for_gear(dropped);
        check(runtime.output.force_n.x==equal_mains.force_n.x
              && runtime.output.moment_n_m.y==equal_mains.moment_n_m.y,
              "a missing main sample preserves aggregate drag without inventing gear yaw");
        force_for_gear({.75,1.,0});
        check(runtime.output.moment_n_m.y>equal_mains.moment_n_m.y,
              "the first valid pair restores differential gear drag");
    }
    force_for_gear({0,1.,0});
    const auto valid_mains=runtime.output;
    force_for_gear({std::numeric_limits<double>::quiet_NaN(),1.,0});
    check(runtime.output.force_n.x==valid_mains.force_n.x && runtime.output.moment_n_m.y==valid_mains.moment_n_m.y,
          "an invalid nose sample preserves the measured difference between the mains");
    const auto prior_body=runtime.body;
    runtime.body.velocity_body_m_s={137,-14,12};
    runtime.body.wind_body_m_s={9,-2,-4};
    runtime.body.sideslip_rad=.124;
    runtime.body.roll_rad=.48;
    brake_position=.5f;
    draw(args.data(),args.size());
    check_mirrored_gear(.375);
    ed_fm_suspension_info ground_contact{};
    ground_contact.struct_compression=.03;
    own_ed_fm_suspension_feedback(0,&ground_contact);
    force_for_gear({0,1,0});
    const auto ground_left=runtime.output.moment_n_m;
    force_for_gear({0,0,1});
    check(ground_left.x==runtime.output.moment_n_m.x && ground_left.y==runtime.output.moment_n_m.y,
          "ground contact keeps its existing asymmetric handling");
    ground_contact.struct_compression=0;
    own_ed_fm_suspension_feedback(0,&ground_contact);
    runtime.model.reset();
    runtime.body=prior_body;
    force_for_gear({0,0,0});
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
    check(left_flap_only.moment_n_m.x>clean_flaps.moment_n_m.x
          &&right_flap_only.moment_n_m.x<clean_flaps.moment_n_m.x,
          "the more extended flap lifts its own wing");
    check(left_flap_only.moment_n_m.y>clean_flaps.moment_n_m.y
          &&right_flap_only.moment_n_m.y<clean_flaps.moment_n_m.y,
          "extra drag yaws toward the more extended flap");
    check(left_flap_only.lift_coefficient==right_flap_only.lift_coefficient
          &&left_flap_only.drag_coefficient==right_flap_only.drag_coefficient,
          "either deployed flap makes the same contribution to total lift and drag");
    const auto full_flaps=output_for_flaps({1,1});
    check(full_flaps.moment_n_m.x==clean_flaps.moment_n_m.x
          &&full_flaps.moment_n_m.y==clean_flaps.moment_n_m.y,"matched flaps do not add roll or yaw");
    check(full_flaps.lift_coefficient>right_flap_only.lift_coefficient
          &&full_flaps.drag_coefficient>right_flap_only.drag_coefficient,
          "a stuck flap reduces lift and drag compared with both flaps deployed");
    const auto partial_flaps=output_for_flaps({.25f,.75f});
    check(std::abs(partial_flaps.lift_coefficient-right_flap_only.lift_coefficient)<1e-12
          &&partial_flaps.drag_coefficient<right_flap_only.drag_coefficient
          &&std::abs(partial_flaps.moment_n_m.x-.5*left_flap_only.moment_n_m.x)<1e-7,
          "partial travel uses each side's lift and induced drag");
    brake_position=.5f;
    const auto mixed=output_for_flaps({.25f,.75f});
    check(args[9]==.375f&&args[10]==.875f&&mixed.lift_coefficient==partial_flaps.lift_coefficient
          &&mixed.drag_coefficient>partial_flaps.drag_coefficient,
          "partial braking preserves the native flap difference and adds only brake drag");
    runtime.output.controls={};
    draw(args.data(),args.size());
    const auto right_flaperon=args[11],left_flaperon=args[12];
    const double half_brake_up=.5*19.6745/25.2293;
    check(std::abs(right_flaperon-(half_brake_up-.0625))<1e-6
          &&std::abs(left_flaperon-(half_brake_up-.1875))<1e-6,
          "outboard flaperons use their own native flap beneath partial braking");
    write_native_flaps=false;
    draw(args.data(),10);
    check(args[9]==.25f&&runtime.input.flap_extension.left==.75,
          "missing brake fraction removes the visible offset from the available side");
    draw(args.data(),args.size());
    check(args[9]==.375f&&args[10]==.875f&&runtime.input.flap_extension.left==.75,
          "a previously omitted side cannot feed its last brake offset into the flight model");
    for(int frame=0;frame<3;++frame) {
        draw(args.data(),args.size());
        check(args[11]==right_flaperon && args[12]==left_flaperon
              &&runtime.input.flap_extension.right==.25 && runtime.input.flap_extension.left==.75,
              "a reused draw buffer cannot accumulate outboard droop or feed it into native flap travel");
    }
    write_native_flaps=true;
    brake_position=0;
    output_for_flaps({.25f,.75f});
    command(145,1);
    simulate(.01);
    check(last_command==145&&runtime.output.lift_coefficient==partial_flaps.lift_coefficient,
          "flap retraction input reaches the Hornet without preempting native flap travel");
    const auto invalid_flap=output_for_flaps({std::numeric_limits<float>::quiet_NaN(),2});
    check(args[9]==.25f && args[10]==1.f,"invalid samples hold the last pose and finite samples stay in bounds");
    check(invalid_flap.lift_coefficient==output_for_flaps({.25f,1}).lift_coefficient,
          "each wing uses the same bounded travel shown on the exterior");
    flap_positions={.5f,0.f};
    args[9]=.5f;
    draw(args.data(),10);
    check(runtime.input.flap_extension.right==.5 && runtime.input.flap_extension.left==1.,
          "a short draw buffer preserves the missing side");
    check(output_for_flaps({0,0}).lift_coefficient==clean_flaps.lift_coefficient,
          "native retraction clears the extra lift");
    output_for_flaps({1,0});
    start();
    check(runtime.input.flap_extension.left==0 && runtime.input.flap_extension.right==0,
          "a new flight starts without a previous flight's split");
    // Isolate the bridge's correction by keeping native thrust and spool fixed.
    f23b_select_callback("ed_fm_get_param", reinterpret_cast<FARPROC>(&steady_engine_value));
    f23b_select_callback("ed_fm_refueling_add_fuel",reinterpret_cast<FARPROC>(&native_fuel_delta));
    const auto unlimited=reinterpret_cast<void(*)(bool)>(f23b_select_callback(
        "ed_fm_unlimited_fuel",reinterpret_cast<FARPROC>(&native_unlimited)));
    f23b::flight_core::runtime_dry_thrust = {};
    runtime.atmosphere = {.4, 300., 10668.};
    runtime.body.velocity_body_m_s = {600., 0., 0.};
    runtime.body.wind_body_m_s = {};
    command(2006, -.55f); // Right engine at maximum dry power throughout.
    const auto left_thrust = [&](float axis,int frames=1) {
        command(2005, axis);
        for(int frame=0;frame<frames;++frame) {
            const double before=fuel_remaining;
            simulate(.01);
            const double applied=runtime.output.engines[0].thrust_n;
            const double supplement=unlimited_fuel?0.:std::max(0.,.6*applied/10000.-1.);
            check(std::abs(fuel_remaining-std::max(0.,before-.01*supplement))<1.e-10 &&
                  runtime.internal_fuel_kg==fuel_remaining,"charge only the current applied gain, once per frame");
        }
        return runtime.output.engines[0].thrust_n;
    };
    const double dry = left_thrust(-.55f);
    const double just_past_dry = left_thrust(-.550004f);
    const double first = left_thrust(-1.f);
    const double full = left_thrust(-1.f,50);
    const double reduced = left_thrust(-.55f);
    const double half = left_thrust(-.775f,50);
    std::cout<<"Mach 2 left engine at 10 ms, dry to full and full to dry (N) "<<first<<" "<<reduced<<std::endl;
    check(dry<first && first<half && half<reduced && reduced<full,"snap commands must traverse the detent blend");
    check(std::abs(just_past_dry - dry) < .1, "small detent crossing must not select full augmented gain");
    check(std::abs(half - (dry + full) / 2.) < .01, "half augmented travel must select intermediate thrust");
    check(std::abs(full - 20000.) < .01 && std::abs(dry - 10000.*f23b::DryThrustSettings{}.end_gain) < .01,
          "maximum dry and full afterburner gains");
    check(std::abs(runtime.output.engines[1].thrust_n - dry) < .01, "one throttle must not move the other engine");
    check(std::abs(left_thrust(-.55f,50) - dry) < .01, "throttle returns to dry without hysteresis");
    const double partial=left_thrust(0.f,50);
    const double chopping=left_thrust(1.f);
    const double chopped=left_thrust(1.f,50);
    check(partial>chopping && chopping>chopped,
          "a partial dry chop must pass through intermediate thrust");
    unlimited(true);
    const double prior=fuel_remaining;
    left_thrust(-1.f,100);
    check(fuel_remaining==prior,"unlimited fuel skips the supplement");
    unlimited(false);
    fuel_remaining=.0005;
    left_thrust(-1.f);
    check(fuel_remaining==0.,"the last frame cannot overdraw the tank");
    start();
    runtime.atmosphere = {.4, 300., 10668.};
    runtime.body.velocity_body_m_s = {600., 0., 0.};
    check(std::abs(left_thrust(-.55f)-dry)<.01,"air start clears prior engine correction");
    SetEnvironmentVariableW(L"F23B_SAVED_GAMES",nullptr);
    std::filesystem::remove_all(profile);
    std::cout<<"NATIVE SPEEDBRAKE PASS: deployment, automatic retraction, input forwarding, invalid samples and reset\n";
    std::cout<<"NATIVE GEAR PASS: independent leg positions, drag interpolation, retraction and input forwarding\n";
    std::cout<<"NATIVE FLAPS PASS: individual draw positions, partial lift and drag, and input forwarding\n";
    std::cout<<"INDEPENDENT BRIDGE PASS: SDK state/control mapping, exact force/moment, native propulsion, rest output\n";
}

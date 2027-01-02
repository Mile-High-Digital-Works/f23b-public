// SPDX-License-Identifier: MIT
#include "tuning.hpp"
#include <fitted_parameters.hpp>
#include <cstring>
#include <iostream>
#include <stdexcept>
using namespace f23b::flight_core;
void check(bool condition,const char* text){if(!condition)throw std::runtime_error(text);}
void check_recovery_path(const Parameters& p) {
    constexpr double rad=3.141592653589793/180.;
    State s;
    s.inertia={31087,240989,168771};s.mass=19300;s.density=sea_level_density;s.sound=340.294;
    s.normal_g=1.4;s.pitch=31*rad;s.alpha=38*rad;
    const auto set_speed=[&](double kias,double tailwind=0.) {
        const Vec3 direction{std::cos(s.alpha),-std::sin(s.alpha),0};
        s.velocity_body=direction*(kias/knots_per_m_s);
        s.wind_body=direction*(tailwind/knots_per_m_s);
    };
    set_speed(120);
    // The nose is above the entry pitch, but the path has already descended to -7 degrees.
    Input pull;pull.pitch=.05;
    const auto released=evaluate(p,s,pull);
    s.recovery_active=recovery_switch(false,p,s);
    const auto first=evaluate(p,s,pull);
    s.recovery_active=recovery_switch(s.recovery_active,p,s);
    const auto second=evaluate(p,s,pull);
    std::cout<<"Recovery at -7 deg, pitch moments (N m) "<<first.moment.z<<" / "<<second.moment.z<<std::endl;
    check(released.valid&&released.load_command>1.&&first.moment.z==released.moment.z&&second.moment.z==released.moment.z,
          "recovery must not alternate pitch commands below the release path");
    // Use the computed angle to test equality independently of trig rounding.
    auto boundary=p;
    boundary.recovery_path_rad=flight_path_angle(s);
    check(!recovery_switch(false,boundary,s)&&!recovery_switch(true,boundary,s),"release wins at the path target");
    bool active=false;
    for(double offset : {.001,-.001,-.001,.001,.001,-.001}) {
        s.alpha=s.pitch-p.recovery_path_rad-offset*rad;
        set_speed(120);
        active=recovery_switch(active,p,s);
        check(active==(offset>0),"recovery follows each crossing of the target path");
    }
    s.alpha=12*rad;
    // A headwind makes the airspeed higher than the body speed. Reverse for a tailwind.
    set_speed(250,-20);
    check(!recovery_switch(false,p,s)&&recovery_switch(true,p,s),"headwind respects recovery speed hysteresis");
    set_speed(270,20);
    check(recovery_switch(false,p,s),"tailwind permits recovery below 260 KIAS");
    set_speed(260.01);check(!recovery_switch(false,p,s),"no recovery entry above 260 KIAS");
    set_speed(259.99);
    s.pitch=30*rad;check(!recovery_switch(false,p,s),"no recovery entry at 30 degrees");
    s.pitch=30.01*rad;check(recovery_switch(false,p,s),"recovery entry above 30 degrees below 260 KIAS");
    set_speed(299.99);check(recovery_switch(true,p,s),"recovery holds below 300 KIAS");
    set_speed(300.01);check(!recovery_switch(true,p,s),"recovery releases above 300 KIAS");
}
// The recovery pushes toward the ground. Past knife edge a push raises the path,
// so it must leave the pilot's load alone.
void check_recovery_direction(const Parameters& p) {
    constexpr double rad=3.141592653589793/180.;
    State s;
    s.inertia={31087,240989,168771};s.mass=19000;s.density=sea_level_density;s.sound=340.294;
    s.normal_g=1;s.alpha=5*rad;s.pitch=40*rad;
    s.velocity_body=Vec3{std::cos(s.alpha),-std::sin(s.alpha),0}*(230/knots_per_m_s);
    Input pull;pull.pitch=.3;
    const auto load=[&](double pitch,double bank,bool active) {
        s.pitch=pitch*rad;s.bank=bank*rad;s.recovery_active=active;return evaluate(p,s,pull).load_command;
    };
    s.pitch=40*rad;s.bank=180*rad;
    check(recovery_switch(false,p,s),"inverted nose-high state reaches the recovery");
    for(double bank : {0.,30.,-60.,80.})check(load(40,bank,true)<0&&load(40,bank,false)>1,"recovery unloads with lift above the horizon");
    for(double bank : {90.,120.,-150.,180.})check(load(40,bank,true)==load(40,bank,false),"recovery leaves the pilot's pull alone past knife edge");
    // A loop passes vertical by changing the bank angle by 180 degrees. The command must stay continuous.
    double previous=load(85,0,true);
    for(int i=1;i<=1000;++i) {
        const double angle=85+i*.01;
        const double next=angle<=90?load(angle,0,true):load(180-angle,180,true);
        check(std::abs(next-previous)<.1,"recovery fades smoothly through vertical");previous=next;
    }
}
int main() {
    const auto defaults=fitted_parameters();auto p=defaults;std::vector<std::string> log;
    check(!tuning::load("__no_such_f23b_tuning_directory__/F23B-tuning.json",p,log),"absent file");
    check(std::memcmp(&p,&defaults,sizeof(p))==0,"absent file preserves parameter bytes");
    for(int i=0;i<600;++i) {
        State s;s.velocity_body={50.+i,-10,2};s.inertia={31087,240989,168771};s.density=.7;
        s.sound=320;s.mass=19000;s.alpha=.1;s.beta=.02;s.normal_g=1;s.angular_rate={.03,.02,.01};
        Input u{double(i%21)/10-1,.3,-.2,0,0,0};
        const auto a=evaluate(defaults,s,u),b=evaluate(p,s,u);
        check(std::memcmp(&a.force,&b.force,sizeof(Vec3))==0&&std::memcmp(&a.moment,&b.moment,sizeof(Vec3))==0
            &&std::memcmp(&a.wanted_acceleration,&b.wanted_acceleration,sizeof(Vec3))==0
            &&a.load_command==b.load_command&&a.lift==b.lift&&a.drag==b.drag&&a.valid==b.valid,"absent file preserves output bytes");
    }
    log.clear();
    check(tuning::apply(R"({"tau_roll":1000,"pitch_wp":-20,"unrecognized":{"nested":[1,true,null]},"c_pitch":0.002})",p,log),"valid JSON");
    check(p.tau_roll==.4&&p.wp==.5&&p.control_power_per_pa.z==.0003,"outside values clamped");
    check(std::any_of(log.begin(),log.end(),[](const auto& x){return x.find("ignored unknown key: unrecognized")!=std::string::npos;}),"unknown key logged");
    check(log.size()==4,"every applied override logged");
    for(const auto* invalid:{"", "{", "{\"tau_roll\":1,}","{\"tau_roll\":.2}","{\"tau_roll\":01}",
                            "{\"tau_roll\":NaN}","{\"tau_roll\":1,\"tau_roll\":2}","{} garbage"}) {
        p=defaults;log.clear();check(!tuning::apply(invalid,p,log),"malformed JSON refused");
        check(std::memcmp(&p,&defaults,sizeof(p))==0,"malformed file preserves defaults");
    }
    p=defaults;log.clear();check(tuning::apply(R"({"tau_roll":1e999,"pitch_wp":"three"})",p,log),"unusable values ignored");
    check(std::memcmp(&p,&defaults,sizeof(p))==0,"nonfinite/nonnumeric values preserve defaults");
    p=defaults;log.clear();f23b::DryThrustSettings dry;
    check(tuning::apply(R"({"dry_gain_end":1.5,"preset":"speed-1"})",p,log,&dry)&&dry.enabled&&dry.end_gain==1.5,"speed preset with order-independent overrides");
    check(std::memcmp(&p,&defaults,sizeof(p))==0,"speed preset does not change aerodynamics");
    p=defaults;check(tuning::apply(R"({"preset":"protect-1"})",p,log),"protect preset");
    State zoom;zoom.density=.8;zoom.velocity_body={150,0,0};zoom.pitch=1.2;
    check(recovery_switch(false,p,zoom),"nose-high slow state starts recovery");
    zoom.pitch=.3;check(recovery_switch(true,p,zoom)&&!recovery_switch(false,p,zoom),"recovery hysteresis");
    zoom.pitch=-.2;check(!recovery_switch(true,p,zoom),"nose-low path releases recovery");
    zoom.pitch=1.2;zoom.weight_on_wheels=true;check(!recovery_switch(true,p,zoom),"ground inhibits recovery");
    zoom.weight_on_wheels=false;
    zoom.pitch=1.2;check(recovery_switch(false,defaults,zoom),"default core starts recovery with no preset");
    check_recovery_path(defaults);
    check_recovery_direction(defaults);
    p=defaults;log.clear();check(tuning::apply(R"({"preset":"candidate-2"})",p,log),"candidate-2 comparison preset");
    check(!recovery_switch(true,p,zoom)&&!recovery_switch(false,p,zoom),"candidate-2 preset has no recovery controller");
    const double limit=50*3.141592653589793/180;
    check(pilot_lateral_scale(defaults,limit,limit,false)==.25,"default reduces roll and pedal at the limit");
    auto reduced=defaults;log.clear();check(tuning::apply(R"({"high_alpha_roll_floor":0.25})",reduced,log),"roll floor key");
    check(pilot_lateral_scale(reduced,limit,0,false)==1&&pilot_lateral_scale(reduced,limit,.3,false)==1,"full roll and pedal below 20 degrees");
    check(std::abs(pilot_lateral_scale(reduced,limit,.5*(limit+reduced.roll_alpha_start_rad),false)-(.5))<1e-12,"scale falls linearly from 20 degrees to the limit");
    check(pilot_lateral_scale(reduced,limit,limit,false)==.25&&pilot_lateral_scale(reduced,limit,1.5,false)==.25,"scale holds the floor at and above the limit");
    check(pilot_lateral_scale(reduced,limit,limit,true)==1,"no reduction on the ground");
    // The released-stick damping ratio is clamped to 0..1. Setting altitude_drag_correction to 0
    // disables the altitude-dependent drag correction.
    auto stage25=defaults;log.clear();
    check(tuning::apply(R"({"released_damping_ratio":3,"altitude_drag_correction":0})",stage25,log),"damping and drag keys");
    check(stage25.released_damping_ratio==1&&stage25.cd0_scale_dense_sigma==0&&stage25.cd0_scale_thin_sigma==0,"damping and drag keys clamp and switch off");
    State thin;thin.velocity_body={442.5,0,0};thin.inertia={31087,240989,168771};thin.density=.38;thin.sound=295;
    thin.mass=19000;thin.alpha=.03;thin.normal_g=1;
    check(evaluate(stage25,thin,{}).drag>evaluate(defaults,thin,{}).drag,"switched-off correction restores the higher Mach 1.5 drag at 35,000 ft");
    thin.density=1.2;thin.velocity_body={170,0,0};thin.sound=340;
    check(evaluate(stage25,thin,{}).drag==evaluate(defaults,thin,{}).drag,"no change at Mach 0.5 near sea level");
    std::cout<<"TUNING PASS: absent byte identity, clamps, unknown keys, JSON validation, finite guards, damping and drag keys\n";
}

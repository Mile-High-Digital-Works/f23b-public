// SPDX-License-Identifier: GPL-3.0-or-later
#include "../flight-core/bridge_model.hpp"
#include "../flight-core/bridge_context.hpp"
#include "ground_contact.hpp"
#include <limits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace f23b::performance;
void require(bool ok, const char* message) {
    if (!ok) { std::fprintf(stderr, "%s\n", message); std::abort(); }
}
void check_approach_wind() {
    namespace core=f23b::flight_core;
    constexpr double rad=3.141592653589793/180.;
    const double saved_pitch=core::sdk_pitch_rad;
    core::sdk_pitch_rad=8.36*rad;
    BodyState b;
    b.altitude_agl_m=304.8;
    b.angle_of_attack_rad=11.36*rad;
    PilotInput u;
    u.gear_extension=1.;u.flap_extension=1.;
    for(double kias : {140.,150.,160.}) {
        const double speed=kias/core::knots_per_m_s;
        const double wind=15./core::knots_per_m_s;
        const double forward=std::sqrt(speed*speed-wind*wind);
        b.velocity_body_m_s={forward*std::cos(b.angle_of_attack_rad),-forward*std::sin(b.angle_of_attack_rad),0};
        double side{},yaw{};
        for(double sign : {1.,-1.}) {
            b.wind_body_m_s.z=sign*wind;
            b.sideslip_rad=std::asin(-sign*wind/speed);
            const auto cross=Model{}.step(.01,{},{},b,u);
            require(std::abs(cross.indicated_airspeed_m_s-speed)<1e-10,"crosswind airspeed");
            require(sign*cross.force_n.z>0 && sign*cross.moment_n_m.y>0,"approach wind must oppose sideslip");
            side+=cross.force_n.z;yaw+=cross.moment_n_m.y;
            // Match the air vector in still air by changing lateral ground speed.
            auto drift=b;
            drift.velocity_body_m_s.z=-b.wind_body_m_s.z;
            drift.wind_body_m_s={};
            const auto calm=Model{}.step(.01,{},{},drift,u);
            require(cross.dynamic_pressure_pa==calm.dynamic_pressure_pa && cross.force_n.z==calm.force_n.z &&
                    cross.moment_n_m.y==calm.moment_n_m.y,"equal relative wind must give equal side response");
            for(double amount : {-.05,-.01,.01,.05}) {
                auto correction=u;
                correction.yaw=amount;
                const auto pedal=Model{}.step(.01,{},{},b,correction);
                require(amount*(pedal.moment_n_m.y-cross.moment_n_m.y)>0,"small pedal correction lost in wind");
                correction.yaw=0.;correction.roll=amount;
                const auto stick=Model{}.step(.01,{},{},b,correction);
                require(amount*stick.moment_n_m.x>0,"small roll correction lost in wind");
            }
            b.weight_on_wheels=true;
            const auto ground=Model{}.step(.01,{},{},b,u);
            require(ground.moment_n_m.y==0. && ground.force_n.z==cross.force_n.z,
                    "ground contact must remove yaw assistance and keep the wind force");
            b.weight_on_wheels=false;
        }
        require(std::abs(side)<1e-8 && std::abs(yaw)<1e-8,"opposite approach winds must mirror");
    }
    core::sdk_pitch_rad=saved_pitch;
}
void contact_tests() {
    f23b::bridge::GroundContact contact;
    auto step = [&](double compression, double force, double dt=.054) {
        contact.sample(1,compression,force);
        contact.sample(2,compression,0);
        return contact.update({0,compression,compression},dt);
    };
    require(contact.update({.1,.1,.1},.01), "ground start lost before feedback");
    require(step(1,1000) && step(.98,1000) && step(.90,0) && step(.82,0) && step(.74,0),
            "startup settling mistaken for liftoff");
    auto support = [&] {
        for (int i=0; i<5; ++i) require(step(.5,1000), "single loaded wheel lost");
    };
    support();
    require(step(.4,0,.3) && step(.3,10), "one zero sample released contact");
    require(step(.29,0) && step(.25,0,.04) && !step(.2,0,.02), "unload timing");
    require(step(.21,10), "touchdown delayed");
    support();
    require(step(.4,0) && step(.4,0), "constant compression lost");
    support();
    require(step(.4,0) && step(.41,0), "recompression ignored");
    support();
    require(step(.4,0) && step(.3,std::numeric_limits<double>::quiet_NaN()),
            "invalid load treated as zero");
    support();
    require(step(.4,0), "unload started too soon");
    contact.sample(1,.3,0);
    require(contact.update({0,.3,.3},.054), "missing wheel treated as unloaded");
    require(!step(0,0) && step(.3,0) && step(.2,0) && step(.1,0),
            "compression fallback lost after airborne reset");
}
int main() {
    contact_tests();
    check_approach_wind();
    Atmosphere air;
    MassState mass;
    PilotInput input;
    input.engine_left_running = input.engine_right_running = false;
    BodyState body;
    body.weight_on_wheels = true;
    // At zero dynamic pressure beta must not create a turning force.
    for (double beta : {-1.0, -.1, .1, 1.0}) {
        Model model;
        body.sideslip_rad = beta;
        require(std::abs(model.step(.01, air, mass, body, input).moment_n_m.y) < 1e-8,
            "parked beta creates artificial yaw torque");
    }
    // Rate damping still opposes actual rotation, including on the ground.
    body.sideslip_rad = 0;
    body.angular_rate_rad_s.y = .1;
    Model damping;
    require(damping.step(.01, air, mass, body, input).moment_n_m.y < 0,
        "ground yaw damping lost");
    // Taxi turns keep 10 percent of the fixed 50 kNm s/rad rate term.
    Model taxi;
    require(std::abs(taxi.step(.01, air, mass, body, input).moment_n_m.y + 500) < 1,
        "taxi yaw damping not reduced to 10 percent");
    body.angular_rate_rad_s.y = 0;
    // A light crosswind retains small physical forces, not the old 5 kNm aid.
    body.wind_body_m_s = {-2, 0, -.2};
    body.sideslip_rad = .1;
    Model wind;
    auto w = wind.step(.01, air, mass, body, input);
    require(std::abs(w.moment_n_m.y) < 100, "crosswind ground torque excessive");
    require(std::abs(w.force_n.z) > 0, "physical crosswind force removed");
    // Compare otherwise identical airborne starts and a ground-to-air transition.
    body.wind_body_m_s = {};
    body.velocity_body_m_s.x = 100;
    Model takeoff, airborne;
    const auto ground = takeoff.step(.01, air, mass, body, input);
    body.weight_on_wheels = false;
    const auto full = airborne.step(.01, air, mass, body, input);
    auto first = takeoff.step(.01, air, mass, body, input);
    const double correction = full.moment_n_m.y - ground.moment_n_m.y;
    require(std::abs(correction) > 4000, "test must exercise original airborne correction");
    require(std::abs(first.moment_n_m.y - ground.moment_n_m.y) < std::abs(correction)*.02,
        "liftoff yaw step");
    for (int i=0; i<100; ++i) {
        auto a=takeoff.step(.01,air,mass,body,input);
        auto b=airborne.step(.01,air,mass,body,input);
        const double blend=std::min(1.,(i+1)*.01/.5);
        const double expected=ground.moment_n_m.y+blend*(b.moment_n_m.y-ground.moment_n_m.y);
        require(std::abs(a.moment_n_m.y-expected)<1e-6,"yaw must blend over half a second");
    }
    body.weight_on_wheels = true;
    body.velocity_body_m_s = {};
    require(std::abs(takeoff.step(.01,air,mass,body,input).moment_n_m.y)<1e-8,
        "touchdown retains beta torque");
}

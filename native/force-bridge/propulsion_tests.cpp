// SPDX-License-Identifier: GPL-3.0-or-later
#include "propulsion.hpp"
#include <cstdlib>
#include <limits>
using namespace f23b;
void near(double actual, double expected) { if(!std::isfinite(actual) || std::abs(actual-expected)>1e-7) std::abort(); }
int main() {
    const DryThrustSettings dry{true};
    // Extra burn follows each engine's applied/native thrust ratio times fuel_economy (0.6).
    near(bridge::extra_fuel_flow(2,10000,20000,false,dry),0.4); // total 2.4 = 0.6 x 2 x 2
    near(bridge::extra_fuel_flow(2,10000,18000,false,dry),0.16);
    near(bridge::extra_fuel_flow(2,10000,15000,false,dry),0); // 0.6 x 1.5 < 1: native burn only
    near(bridge::extra_fuel_flow(2,10000,5000,false,dry),0);
    near(bridge::extra_fuel_flow(2,0,20000,false,dry),0);
    near(bridge::extra_fuel_flow(2,10000,20000,true,dry),0);
    near(bridge::extra_fuel_flow(2,10000,20000,false,DryThrustSettings{false}),0);
    for(double bad:{-1.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
        near(bridge::extra_fuel_flow(bad,10000,20000,false,dry),0);
        near(bridge::extra_fuel_flow(2,bad,20000,false,dry),0);
        near(bridge::extra_fuel_flow(2,10000,bad,false,dry),0);
    }
    for(double mach:{0.,1.,1.3,1.6,2.,2.5})for(double rpm:{0.,.212,.5,.9,1.1}) {
        near(bridge::development_engine_gain(rpm,mach,.9,DryThrustSettings{false}),bridge::native_engine_gain(rpm));
        near(bridge::development_engine_gain(rpm,mach,1.,dry),bridge::native_engine_gain(rpm));
        if(mach<=1.3)near(bridge::development_engine_gain(rpm,mach,.775,dry),bridge::native_engine_gain(rpm));
    }
    near(bridge::development_engine_gain(.9,2.,.775,dry),dry.end_gain);
    near(bridge::development_engine_gain(.212,2.,.775,dry),1.);
    performance::MassState mass;
    mass.center_of_mass_m = {-.65, -.03348, 0};
    performance::Output o;
    bridge::add_native_engine(o,mass,0,10000,.1,.9);
    bridge::add_native_engine(o,mass,1,10000,.1,.9);
    near(o.force_n.x,40000);
    near(o.moment_n_m.y,0); // symmetric thrust cannot add yaw at symmetric CG
    near(o.moment_n_m.z,(-.03348+.320670754)*40000);
    near(o.fuel_flow_kg_s,.2); // native fuel flow is counted once, never scaled
    o={};
    bridge::add_native_engine(o,mass,0,4000,0,.9); // native windmilling residual
    bridge::add_native_engine(o,mass,1,10000,.1,.9);
    near(o.force_n.x,20000);
    near(o.moment_n_m.y,1.311020017*20000);
    near(o.engines[0].thrust_n,0);
    o={};
    bridge::add_native_engine(o,mass,0,std::numeric_limits<double>::quiet_NaN(),.1,.9);
    bridge::add_native_engine(o,mass,1,10000,std::numeric_limits<double>::infinity(),.9);
    near(o.force_n.x,0);

    // Reproduce native readings from the previously rolling hot-start run.
    // No braking, contact state, or input-axis estimate participates in gain.
    for (double rpm : {0.0, .212347, .268791, .30}) {
        o = {};
        bridge::add_native_engine(o,mass,0,1755.0,.0916406,rpm);
        bridge::add_native_engine(o,mass,1,1755.0,.0916406,rpm);
        near(o.force_n.x,3510.0);
        near(o.fuel_flow_kg_s,.1832812);
        near(o.moment_n_m.y,0);
    }
    // MIL/AB retain the full accepted gain, even at low absolute thrust.
    for (double rpm : {.70, .886287, 1.0, 1.038962}) {
        for (double thrust : {1000.0, 10000.0, 107562.0}) {
            o = {};
            bridge::add_native_engine(o,mass,0,thrust,.1,rpm);
            near(o.force_n.x,2*thrust);
        }
    }
    double previous_gain=1;
    for (int i=0;i<=12000;++i) {
        const double rpm=i/10000.0;
        const double gain=bridge::native_engine_gain(rpm);
        if (gain<previous_gain || gain<1 || gain>2 || gain-previous_gain>.000376) std::abort();
        previous_gain=gain;
    }
    // Zero-slope endpoints prevent a new discontinuity on spool up/down.
    constexpr double h=1e-6;
    for (double boundary : {.30,.70}) {
        const double slope=(bridge::native_engine_gain(boundary+h)-bridge::native_engine_gain(boundary-h))/(2*h);
        if (std::abs(slope)>1e-4) std::abort();
    }
    // Independent engine state: one idle, one powered; native cutoff still wins.
    o={};
    bridge::add_native_engine(o,mass,0,1755,.09,.212347);
    bridge::add_native_engine(o,mass,1,10000,.2,.9);
    near(o.force_n.x,21755);
    near(o.moment_n_m.y,1.311020017*(20000-1755));
    o={};
    bridge::add_native_engine(o,mass,0,10000,0,.9);
    near(o.force_n.x,0);
    near(bridge::native_engine_gain(std::numeric_limits<double>::quiet_NaN()),1);
    near(bridge::native_engine_gain(std::numeric_limits<double>::infinity()),1);
    o={};
    bridge::add_native_engine(o,mass,0,-10000,.1,.9);
    near(o.force_n.x,0);

    // The accepted endpoints bound the correction through the augmented range.
    const DryThrustSettings defaults;
    near(bridge::development_engine_gain(.9,2.,.775,defaults),defaults.end_gain);
    near(bridge::development_engine_gain(.9,2.,1.,defaults),2.);
    near(bridge::development_engine_gain(.9,1.2221,.775,defaults),2.);
    near(bridge::development_engine_gain(.9,2.,std::numeric_limits<double>::infinity(),defaults),defaults.end_gain);

    // A slow lever move tracks exactly. A reversal changes direction immediately.
    const double mil=bridge::maximum_dry_throttle;
    near(bridge::correction_throttle(mil,mil+.002,.01),mil+.002);
    near(bridge::correction_throttle(mil,0.,.22),mil*.5);
    near(bridge::correction_throttle(mil,1.,.22),1.);
    const double rising=bridge::correction_throttle(mil,1.,.01);
    near(bridge::correction_throttle(rising,0.,.01),mil);
    for(double dt:{0.,-1.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()})
        near(bridge::correction_throttle(mil,1.,dt),mil);
    near(bridge::correction_throttle(mil,std::numeric_limits<double>::quiet_NaN(),.01),mil);
    for(double target:{0.,.2,.5,.774,.775,.8875,1.}) {
        for(double start:{0.,mil,1.}) {
            for(int steps:{1,5,10,20,50}) {
                double position=start;
                for(int i=0;i<steps;++i)
                    position=bridge::correction_throttle(position,target,.1/steps);
                near(position,bridge::correction_throttle(start,target,.1));
                near(bridge::correction_throttle(position,target,.5),target);
            }
        }
    }

    // Hold a partial dry setting while crossing the Mach blend. Neither
    // throttle motion nor the native sample itself receives a second lag.
    for(double mach:{1.2,1.225,1.25,1.275,1.3,2.}) {
        double position=mil;
        double last=1.e9;
        for(int i=0;i<50;++i) {
            position=bridge::correction_throttle(position,.5,.01);
            performance::Output frame;
            bridge::add_native_engine(frame,mass,0,10000.,.1,.9,mach,defaults,position);
            if(frame.force_n.x>last)std::abort();
            last=frame.force_n.x;
        }
        near(position,.5);
        near(last,10000.*bridge::development_engine_gain(.9,mach,.5,defaults)
            *bridge::supersonic_idle_factor(mach,.5,defaults));
    }
    // Native motion during a snap must be visible on that same frame.
    performance::Output current;
    bridge::add_native_engine(current,mass,0,4000.,.6,.9,2.,defaults,rising);
    bridge::add_native_engine(current,mass,1,10000.,0.,.9,2.,defaults,rising);
    near(current.force_n.x,4000.*bridge::development_engine_gain(.9,2.,rising,defaults));
    near(current.engines[1].thrust_n,0.);
    near(current.fuel_flow_kg_s,.6);

    // Requested idle checks use the real force/moment/fuel output path.
    for(double mach:{0.,.9,1.2,1.25,1.3,1.6,2.,2.47})
        for(double throttle:{0.,.2,.5,.774,.775,.9,1.})
            for(double rpm:{.212,.5,.93,1.05}) {
                performance::Output after;
                bridge::add_native_engine(after,mass,0,10000,.1,rpm,mach,defaults,throttle);
                if(mach<=1.2||throttle>=.775) {
                    const double thrust=10000.*bridge::development_engine_gain(rpm,mach,throttle,defaults);
                    near(after.force_n.x,thrust);
                    near(after.moment_n_m.y,-1.311020017*thrust);
                    near(after.moment_n_m.z,(mass.center_of_mass_m.y+.320670754)*thrust);
                }
                near(after.fuel_flow_kg_s,.1);
                near(bridge::supersonic_idle_factor(mach,throttle,DryThrustSettings{false}),1.);
            }
    performance::Output idle,military;
    bridge::add_native_engine(military,mass,0,10000,.1,.93,1.6,defaults,.775);
    bridge::add_native_engine(idle,mass,0,10000,.1,.93,1.6,defaults,0.);
    near(idle.force_n.x,bridge::supersonic_idle_fraction*military.force_n.x);
    double previous_thrust=-1.;
    for(int i=0;i<=1000;++i) {
        performance::Output sample;
        bridge::add_native_engine(sample,mass,0,10000,.1,.93,1.6,defaults,i/1000.);
        if(sample.force_n.x<=previous_thrust)std::abort();
        previous_thrust=sample.force_n.x;
    }
}

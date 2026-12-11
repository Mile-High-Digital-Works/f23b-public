// SPDX-License-Identifier: MIT
// Display the flight core's control effort on the licensed exterior.
#pragma once
#include "core.hpp"

namespace f23b::flight_core {
struct SurfaceMotion {
    double pitch{},roll{},yaw{};

    void advance(const Parameters& p,const State& s,const Input& u,const Output& o,double speed,double dt) {
        double pitch_target=u.pitch,roll_target=u.roll,yaw_target=u.pedal;
        if(!s.weight_on_wheels && o.dynamic_pressure>0 && speed>0) {
            // These are visual estimates. The native fit gives net angular acceleration,
            // including damping. A surface also needs some travel to sustain a roll,
            // an incremental normal load, or a steady sideslip.
            constexpr double radians=3.14159265358979323846/180.;
            constexpr double elevon_throw=(25.2293+24.3155)*.5*radians;
            constexpr double paired_tail_throw=(18.3061+(8.4823+8.5265)*.5)*.5*radians;
            constexpr double elevon_arm_m=(5.0644+5.0720)*.5;
            const auto effort=[&](double acceleration,double authority) {
                return authority>0 ? acceleration/(authority*o.dynamic_pressure) : 0.;
            };
            const double sa=std::sin(s.alpha);
            const double lift_slope=o.dynamic_pressure*p.area_m2*sample(p.cla,speed/s.sound);
            const double load_incidence=lift_slope>0 ? (s.normal_g-1)*s.mass*gravity/lift_slope : 0.;
            pitch_target=effort(o.wanted_acceleration.z,p.control_power_per_pa.z)+load_incidence/elevon_throw;
            roll_target=effort(o.wanted_acceleration.x,p.control_power_per_pa.x)
                +std::atan2(s.angular_rate.x*elevon_arm_m,speed)/elevon_throw;
            yaw_target=effort(o.wanted_acceleration.y,p.control_power_per_pa.y*(1+p.yaw_alpha_power_gain*sa*sa))
                +s.beta/paired_tail_throw;
        }
        pitch=surface_position(pitch,bounded(pitch_target,1.),1,4,dt);
        roll=surface_position(roll,bounded(roll_target,1.),1,4,dt);
        yaw=surface_position(yaw,bounded(yaw_target,1.),1,4,dt);
    }
};

// The mesh applies pitch on a parent hinge before adding roll or pedal on its
// child. Both branches share the remaining physical travel. Native 13/14 are slats.
template<class Write> void write_surface_arguments(const SurfaceMotion& motion,FlapTravel flaps,double brake,Write write) {
    const auto finite_axis=[](double value) { return std::isfinite(value)?bounded(value,1.):0.; };
    const double pitch=finite_axis(motion.pitch),roll=finite_axis(motion.roll),yaw=finite_axis(motion.yaw);
    const double deployment=std::max(0.,finite_axis(brake));
    const double right_flap=std::max(0.,finite_axis(flaps.right)),left_flap=std::max(0.,finite_axis(flaps.left));
    // Add equal downward travel, preserving the measured difference between sides.
    const double down=deployment*(1.-std::max(right_flap,left_flap));
    write(9,right_flap+down); write(10,left_flap+down);
    const auto remaining=[](double shared,double command) { return bounded(shared+command,1.)-shared; };
    const double right=remaining(pitch,roll),left=remaining(pitch,-roll);
    // Project visual choice: match the clean brake angles using the licensed
    // inboard-down and outboard-up endpoints. Native travel owns timing.
    // Yield the common upward motion first at either a child or combined stop.
    constexpr double outer_brake_ratio=19.6745/25.2293;
    const double headroom=1.-std::max(0.,pitch)-std::max(right,left);
    const double up=std::min(deployment*outer_brake_ratio,std::max(0.,headroom));
    // Full flap uses half the down-stop command (12.16 degrees on the exported hinge).
    // Both wings relinquish common droop at a stop to retain roll differential.
    // Fade it out as the speedbrake takes over the outboard panels.
    constexpr double landing_droop=.5;
    const double down_room=std::max(0.,1.+std::min(0.,pitch)+std::min(right,left));
    const double droop=landing_droop*(1.-deployment);
    write(11,right+up-std::min(droop*right_flap,down_room));
    write(12,left+up-std::min(droop*left_flap,down_room));
    write(15,pitch); write(16,pitch);
    // Both drives turn the same shaft. Express the parent angle as a
    // fraction of the corresponding, asymmetric standalone pedal stop.
    const double right_tail=pitch*(pitch>=0 ? 9.186781/18.306143 : 4.247444/8.482302);
    const double left_tail=pitch*(pitch>=0 ? 9.186781/18.306143 : 4.258524/8.526631);
    write(17,remaining(right_tail,yaw)); write(18,remaining(left_tail,-yaw));
}
}

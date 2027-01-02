// SPDX-License-Identifier: MIT
// Original implementation of F23B_V15_FLIGHT_CORE_SPEC.md. No propulsion.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace f23b::flight_core {
constexpr double gravity = 9.80665;
constexpr double sea_level_density = 1.225;
constexpr double knots_per_m_s = 1.943844;
struct Vec3 { double x{}, y{}, z{}; };
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline Vec3 operator*(Vec3 a, double b) { return {a.x*b,a.y*b,a.z*b}; }
inline double dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline bool finite(Vec3 a) { return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z); }
template<std::size_t N> struct Table { std::array<double,N> x{}, y{}; };
template<std::size_t N> inline double sample(const Table<N>& table,double value) {
    if(value<=table.x.front()) return table.y.front();
    for(std::size_t i=1;i<N;++i) if(value<=table.x[i]) {
        const double width=table.x[i]-table.x[i-1];
        if(!(width>0)) return 0;
        const double u=(value-table.x[i-1])/width;
        return table.y[i-1]+u*(table.y[i]-table.y[i-1]);
    }
    return table.y.back();
}
struct Parameters {
    double area_m2{};
    Table<12> cla, alpha0, cd0, induced_k, clmax, alpha_limit;
    Table<2> roll_limit;
    double dcd_brake{},dcd_gear{},dcd_flap{},flap_lift{},high_alpha_drag{};
    double n_max{},n_min{},wp{},kn{},pitch_damping{},tau_roll{};
    double k_beta{},k_r{},cy_beta{},tau_yaw{},pedal_rate{};
    double yaw_alpha_power_gain{},alpha_guard_gain{},alpha_guard_power_gain{},neutral_stick_width{};
    Vec3 control_power_per_pa{};
    double lift_break_fraction{},post_stall_decrease_per_rad{},alpha_feedback_s_inv{};
    double force_bound_n{},moment_bound_nm{};
    // Carefree handling uses project settings. Low-speed
    // recovery: below recovery_kias with the nose above recovery_pitch the law
    // commands a pushover toward recovery_path. Zero speed disables it.
    double recovery_kias{260},recovery_pitch_rad{.7853981633974483},recovery_path_rad{-.08726646259971647};
    // Pilot roll and pedal commands fall linearly from full at roll_alpha_start
    // to high_alpha_roll_floor at the alpha limit. A floor of one disables this.
    // The value here leaves it off. fitted_parameters.hpp sets the floor the aircraft flies with.
    double roll_alpha_start_rad{.3490658503988659},high_alpha_roll_floor{1.};
    double positive_load_limit{},negative_load_limit{-1};
    // Pitch damping increases to reduce oscillation after manoeuvring. With the stick
    // centred, pitch damping rises so the short-period damping ratio is at least this value.
    // Zero keeps the fixed damping.
    double released_damping_ratio{};
    // Zero-lift drag scale by Mach
    // at two air densities, fitted to the old build's recorded level accelerations at 15,000 ft
    // and 35,000 ft; linear in density between them and held outside. Zero densities switch it off.
    Table<21> cd0_scale_dense{},cd0_scale_thin{};
    double cd0_scale_dense_sigma{},cd0_scale_thin_sigma{};
};
// PROJECT CHOICES: side regions inner/centre/outer = .5/.3/.2.
// Cell IDs are from the installed ED _Common/Damage.lua, DCS 2.9.30.28738.
struct Damage {
    std::array<double,3> left{1,1,1},right{1,1,1};
    std::array<double,4> fins{1,1,1,1}; // left top/centre, right top/centre
    void set(int cell,double integrity) {
        if(!std::isfinite(integrity))return;
        integrity=std::clamp(integrity,0.,1.);
        switch(cell) {
        case 35:left[0]=integrity;break; case 29:left[1]=integrity;break; case 23:left[2]=integrity;break;
        case 36:right[0]=integrity;break; case 30:right[1]=integrity;break; case 24:right[2]=integrity;break;
        case 39:fins[0]=integrity;break; case 41:fins[1]=integrity;break;
        case 40:fins[2]=integrity;break; case 42:fins[3]=integrity;break;
        default:break; // Native engines keep all engine damage.
        }
    }
    static double wing(const std::array<double,3>& a) {return .5*a[0]+.3*a[1]+.2*a[2];}
    double fin() const {return .25*(fins[0]+fins[1]+fins[2]+fins[3]);}
    bool changed() const {
        for(double v:left)if(v!=1)return true;
        for(double v:right)if(v!=1)return true;
        for(double v:fins)if(v!=1)return true;
        return false;
    }
};
struct State {
    Vec3 velocity_body{},wind_body{},angular_rate{},inertia{};
    double density{},sound{},mass{},alpha{},beta{},pitch{},bank{},normal_g{};
    bool weight_on_wheels{};
    bool recovery_active{};
    Damage damage{};
    double altitude_agl_m{}; // Aircraft reference height. Zero means no usable clearance.
};
struct FlapTravel {
    double left{},right{};
    constexpr FlapTravel() = default;
    // Earlier recordings and the offline card API carry one symmetric position.
    constexpr FlapTravel(double both) : left(both),right(both) {}
    constexpr FlapTravel(double port,double starboard) : left(port),right(starboard) {}
    double mean() const { return .5*(left+right); }
};
struct Input {
    double pitch{},roll{},pedal{},brake{},gear{};
    FlapTravel flap{};
    double main_gear_left_minus_right{};
};
struct Output { Vec3 force{},moment{},wanted_acceleration{}; double lift{},drag{},load_command{},dynamic_pressure{}; bool valid{},g_limiter_active{},alpha_limiter_active{}; };
template<std::size_t N> inline bool valid_table(const Table<N>& table) {
    for(std::size_t i=0;i<N;++i) {
        if(!std::isfinite(table.x[i])||!std::isfinite(table.y[i])) return false;
        if(i>0&&!(table.x[i]>table.x[i-1])) return false;
    }
    return true;
}
inline bool valid_parameters(const Parameters& p) {
    if(!valid_table(p.cla)||!valid_table(p.alpha0)||!valid_table(p.cd0)||!valid_table(p.induced_k)
       ||!valid_table(p.clmax)||!valid_table(p.alpha_limit)||!valid_table(p.roll_limit)
       ||!finite(p.control_power_per_pa)) return false;
    for(double value:{p.area_m2,p.dcd_brake,p.dcd_gear,p.dcd_flap,p.flap_lift,p.n_max,p.n_min,
                      p.wp,p.kn,p.pitch_damping,p.tau_roll,p.k_beta,p.k_r,p.cy_beta,p.tau_yaw,p.pedal_rate,p.high_alpha_drag,
                      p.yaw_alpha_power_gain,p.alpha_guard_gain,p.alpha_guard_power_gain,p.neutral_stick_width,
                      p.lift_break_fraction,p.post_stall_decrease_per_rad,p.alpha_feedback_s_inv,
                      p.force_bound_n,p.moment_bound_nm,p.recovery_kias,p.recovery_pitch_rad,p.recovery_path_rad,
                      p.roll_alpha_start_rad,p.high_alpha_roll_floor,p.positive_load_limit,p.negative_load_limit,
                      p.released_damping_ratio,p.cd0_scale_dense_sigma,p.cd0_scale_thin_sigma}) if(!std::isfinite(value)) return false;
    if(p.high_alpha_roll_floor<0||p.high_alpha_roll_floor>1) return false;
    if(p.released_damping_ratio<0||p.released_damping_ratio>1) return false;
    if(p.cd0_scale_dense_sigma>0&&!(p.cd0_scale_dense_sigma>p.cd0_scale_thin_sigma&&p.cd0_scale_thin_sigma>0
        &&valid_table(p.cd0_scale_dense)&&valid_table(p.cd0_scale_thin))) return false;
    return p.area_m2>0&&p.force_bound_n>0&&p.moment_bound_nm>0&&p.tau_roll>0&&p.tau_yaw>0
        &&p.lift_break_fraction>0&&p.lift_break_fraction<1&&p.control_power_per_pa.x>=0
        &&p.control_power_per_pa.y>=0&&p.control_power_per_pa.z>=0&&p.high_alpha_drag>=0
        &&p.yaw_alpha_power_gain>=0&&p.alpha_guard_gain>=0&&p.alpha_guard_power_gain>=0&&p.neutral_stick_width>=0;
}
inline double bounded(double v,double limit) { return std::clamp(v,-limit,limit); }
// One when the altitude drag correction is off; otherwise the density-blended table scale.
inline double cd0_scale(const Parameters& p,double mach,double density) {
    if(!(p.cd0_scale_dense_sigma>0))return 1.;
    const double sigma=density/sea_level_density;
    const double w=std::clamp((p.cd0_scale_dense_sigma-sigma)/(p.cd0_scale_dense_sigma-p.cd0_scale_thin_sigma),0.,1.);
    return (1-w)*sample(p.cd0_scale_dense,mach)+w*sample(p.cd0_scale_thin,mach);
}
inline double flight_path_angle(const State& s) {
    const auto v=s.velocity_body-s.wind_body;const double speed=std::sqrt(dot(v,v));
    if(speed<1e-6)return 0;
    return std::asin(std::clamp((v.x*std::sin(s.pitch)+v.y*std::cos(s.pitch)*std::cos(s.bank)
        -v.z*std::cos(s.pitch)*std::sin(s.bank))/speed,-1.,1.));
}
// Explicit controller state, owned by the caller. The aerodynamic evaluator
// remains a pure function. Hysteresis keeps a started recovery active until
// the flight path is nose-low, rather than releasing at the entry threshold.
inline bool recovery_switch(bool previous,const Parameters& p,const State& s) {
    if(p.recovery_kias<=0||s.weight_on_wheels)return false;
    const auto v=s.velocity_body-s.wind_body;
    const double kias=std::sqrt(dot(v,v))*knots_per_m_s*std::sqrt(std::max(0.,s.density)/sea_level_density);
    // At high incidence the nose can still be up after the path reaches
    // its target. Apply the same path gate on entry and while active.
    const bool eligible=previous ? kias<p.recovery_kias+40
                                 : kias<p.recovery_kias&&s.pitch>p.recovery_pitch_rad;
    return eligible&&flight_path_angle(s)>p.recovery_path_rad;
}
// A full roll or pedal input at high alpha builds sideslip faster than the
// weaker yaw control can remove it. Scale the pilot command toward the limit.
inline double pilot_lateral_scale(const Parameters& p,double alpha_limit,double alpha,bool weight_on_wheels) {
    if(weight_on_wheels)return 1.;
    return std::clamp((alpha_limit-alpha)/std::max(1e-3,alpha_limit-p.roll_alpha_start_rad),p.high_alpha_roll_floor,1.);
}
inline double high_alpha_drag_coefficient(const Parameters& p,double mach,double alpha) {
    // Separated normal-pressure drag: normal dynamic pressure scales as
    // sin(alpha)^2; projection onto the air path adds abs(sin(alpha)).
    // The nonnegative coefficient is fitted to recordings, not an aircraft
    // value taken from another model. The measured lift curve stays separate.
    const double incidence=std::abs(std::sin(alpha-sample(p.alpha0,mach)));
    return p.high_alpha_drag*incidence*incidence*incidence;
}
inline double lift_coefficient(const Parameters& p,double mach,double alpha,double flap) {
    const double slope=sample(p.cla,mach),zero=sample(p.alpha0,mach);
    const double raw=slope*(alpha-zero)+p.flap_lift*std::clamp(flap,0.,1.);
    const double maximum=sample(p.clmax,mach),point=p.lift_break_fraction*maximum;
    if(!(maximum>0)||!(slope>0)) return 0;
    double lift=std::abs(raw);
    if(lift>point) lift=point+(maximum-point)*std::tanh((lift-point)/(maximum-point));
    const double peak_alpha=maximum/slope;
    const double excess=std::max(0.,std::abs(alpha-zero)-peak_alpha);
    lift*=std::clamp(1-p.post_stall_decrease_per_rad*excess,.1,1.);
    return std::copysign(lift,raw);
}
// Stage 61 exterior bounds give a 43.27 ft span and a wing plane about 2.81 ft
// below the aircraft reference at zero pitch. Use the centre of that plane.
// Project limits for the approach replay. Retain the original contact region
// below 10 ft and blend to the first supported flare height at 16 ft.
inline double ground_drag_relief(const State& s,double mach) {
    constexpr double foot=.3048,span=13.189,wing_offset=.856;
    if(s.weight_on_wheels || !std::isfinite(s.altitude_agl_m) || s.altitude_agl_m<=10*foot
       || s.altitude_agl_m>=span+wing_offset || mach>=.4) return 0;
    const auto ramp=[](double x) {
        const double t=std::clamp(x,0.,1.);
        return t*t*(3-2*t);
    };
    constexpr double deg=3.141592653589793/180;
    const double wing_height=s.altitude_agl_m-wing_offset*std::cos(s.pitch)*std::cos(s.bank);
    const double height=ramp((s.altitude_agl_m-10*foot)/(6*foot))*
        ramp((span-wing_height)/(span-(16*foot-wing_offset)));
    // Reduce only the lift-dependent term. Fade out before high speed,
    // deep incidence, steep bank or a large sideslip.
    const double pose=ramp(s.alpha/(5*deg))*ramp((20*deg-std::abs(s.alpha))/(5*deg))*
        ramp((20*deg-std::abs(s.pitch))/(5*deg))*ramp((15*deg-std::abs(s.bank))/(10*deg))*
        ramp((10*deg-std::abs(s.beta))/(5*deg));
    return .05*height*pose*ramp((.4-mach)/.1);
}
inline Output evaluate(const Parameters& p,const State& s,const Input& u) {
    Output o;
    if(!valid_parameters(p)||!finite(s.velocity_body)||!finite(s.wind_body)||!finite(s.angular_rate)||!finite(s.inertia)
       ||!std::isfinite(s.density)||!std::isfinite(s.sound)||!std::isfinite(s.mass)
       ||!std::isfinite(s.alpha)||!std::isfinite(s.beta)||!std::isfinite(s.pitch)
       ||!std::isfinite(s.bank)||!std::isfinite(s.normal_g)
       ||!std::isfinite(u.pitch)||!std::isfinite(u.roll)||!std::isfinite(u.pedal)
       ||!std::isfinite(u.brake)||!std::isfinite(u.gear)||!std::isfinite(u.main_gear_left_minus_right)
       ||!std::isfinite(u.flap.left)||!std::isfinite(u.flap.right)
       ||!(s.mass>0)||!(s.sound>0)||s.density<0||!(p.area_m2>0)
       ||!(s.inertia.x>0)||!(s.inertia.y>0)||!(s.inertia.z>0)) return o;
    const Vec3 air=s.velocity_body-s.wind_body;
    const double speed=std::sqrt(dot(air,air)),pressure=.5*s.density*speed*speed;
    if(!(pressure>0)||speed<1e-6) { o.valid=true;return o; }
    const double mach=speed/s.sound;
    const double left_flap=std::clamp(u.flap.left,0.,1.),right_flap=std::clamp(u.flap.right,0.,1.);
    const double left_cl=lift_coefficient(p,mach,s.alpha,left_flap);
    const double induced=sample(p.induced_k,mach)*(1-ground_drag_relief(s,mach));
    const double half_load=.5*pressure*p.area_m2;
    const double left_wing=Damage::wing(s.damage.left),right_wing=Damage::wing(s.damage.right);
    const double wing_authority=.5*(left_wing+right_wing),fin_authority=s.damage.fin();
    // Keep the recorded v1.6 operation order for matched flaps.
    const auto total_cd=[&](double cl,double flap) {
        return sample(p.cd0,mach)*cd0_scale(p,mach,s.density)+induced*cl*cl
            +high_alpha_drag_coefficient(p,mach,s.alpha)+p.dcd_brake*std::clamp(u.brake,0.,1.)
            +p.dcd_gear*std::clamp(u.gear,0.,1.)+p.dcd_flap*flap;
    };
    const Vec3 along=air*(1/speed);
    Vec3 up={0,1,0}; up=up-along*dot(up,along);
    const double up_length=std::sqrt(dot(up,up));
    if(up_length<1e-9) return o;
    up=up*(1/up_length);
    const Vec3 side=cross(along,up);
    Vec3 wing_moment{};
    if(left_flap!=right_flap || wing_authority<1.) {
        const double right_cl=lift_coefficient(p,mach,s.alpha,right_flap);
        const double clean_cl=lift_coefficient(p,mach,s.alpha,0.);
        const auto flap_drag=[&](double cl,double position) {
            return induced*(cl*cl-clean_cl*clean_cl)+p.dcd_flap*position;
        };
        const double left_extra_cd=flap_drag(left_cl,left_flap),right_extra_cd=flap_drag(right_cl,right_flap);
        o.lift=half_load*(left_cl*left_wing+right_cl*right_wing);
        const double flap_lift_difference=half_load*((left_cl-clean_cl)*left_wing-(right_cl-clean_cl)*right_wing);
        const double flap_drag_difference=half_load*(left_extra_cd*left_wing-right_extra_cd*right_wing);
        // Mean distance of the two flap planform centroids from the model centreline.
        // X forward, Y up, Z right. Apply only the flap increment at this arm.
        constexpr double flap_arm_m=3.27089;
        wing_moment=cross({0,0,-flap_arm_m},up*flap_lift_difference-along*flap_drag_difference);
        // Retain the established bare-wing damage arm and drag penalty.
        wing_moment.x+=half_load*clean_cl*(left_wing-right_wing)*4.;
        o.drag=pressure*p.area_m2*total_cd(clean_cl,0.)
              +half_load*(left_wing*left_extra_cd+right_wing*right_extra_cd);
        o.drag+=pressure*p.area_m2*.12*(1-wing_authority);
    } else {
        o.lift=pressure*p.area_m2*left_cl;
        o.drag=pressure*p.area_m2*std::max(0.,total_cd(left_cl,left_flap));
    }
    o.drag=std::max(0.,o.drag);
    o.force=along*(-o.drag)+up*o.lift+side*(pressure*p.area_m2*p.cy_beta*s.beta);
    const double stick=std::clamp(u.pitch,-1.,1.);
    double command=stick>=0 ? 1+stick*(p.n_max-1) : 1+stick*(1-p.n_min);
    if(p.recovery_kias>0&&s.recovery_active&&!s.weight_on_wheels) {
        const double gamma=flight_path_angle(s);
        const double recovery_load=std::clamp(std::cos(gamma)+speed/gravity*.5*(p.recovery_path_rad-gamma),p.n_min,1.);
        // A pushover lowers the path only while lift points up. Fade the limit out
        // over the last 2.5 degrees before vertical or knife edge. Inverted, the pilot's
        // own load already turns the path down and must not be reversed.
        const double lift_up=std::cos(s.pitch)*std::cos(s.bank);
        const double fade=std::clamp(lift_up/.043619387365336,0.,1.); // cos 87.5 degrees
        const double weight=fade*fade*(3.-2.*fade);
        command+=weight*(std::min(command,recovery_load)-command);
    }
    const double limit=sample(p.alpha_limit,mach);
    // A fixed achievable-load cap creates a steady load error and can prevent
    // the full-aft input from reaching the high-alpha envelope. Instead bound
    // the command by the remaining alpha-rate margin. At the limit it becomes
    // the sensed load, removing the positive load-error term from inversion.
    const double alpha_margin=speed/gravity*p.alpha_feedback_s_inv*(limit-s.alpha);
    command=std::min(command,s.normal_g+alpha_margin);
    const double path_rate=gravity/speed*(s.normal_g-std::cos(s.pitch)*std::cos(s.bank));
    double pitch_rate=gravity/speed*(command-std::cos(s.pitch)*std::cos(s.bank));
    pitch_rate=std::min(pitch_rate,path_rate+p.alpha_feedback_s_inv*(limit-s.alpha));
    const double kias=speed*knots_per_m_s*std::sqrt(s.density/sea_level_density);
    const double high_alpha_scale=pilot_lateral_scale(p,limit,s.alpha,s.weight_on_wheels);
    const double roll_rate=std::clamp(u.roll,-1.,1.)*high_alpha_scale*sample(p.roll_limit,kias);
    double roll_acceleration=bounded((roll_rate-s.angular_rate.x)/p.tau_roll,p.control_power_per_pa.x*pressure);
    if(s.damage.changed())roll_acceleration*=wing_authority;
    // Body axes are X forward, Y up, Z right. Rotation alone gives
    // beta_dot = r*cos(alpha) + p*sin(alpha). Include that roll coupling,
    // and the nonrotating air-velocity derivative from force and gravity.
    // Native thrust stays in the bridge; no engine model enters this law.
    const double sa=std::sin(s.alpha),ca=std::cos(s.alpha),sb=std::sin(s.beta);
    const double cb=std::max(.25,std::cos(s.beta)),safe_ca=std::max(.25,ca);
    const Vec3 acceleration=o.force*(1/s.mass)+Vec3{-gravity*std::sin(s.pitch),
        -gravity*std::cos(s.pitch)*std::cos(s.bank),gravity*std::cos(s.pitch)*std::sin(s.bank)};
    const double beta_external=(acceleration.z-sb*dot(acceleration,along))/(speed*cb);
    const double beta_rate=s.angular_rate.y*ca+s.angular_rate.x*sa+beta_external;
    const double alpha_rate=s.angular_rate.z-(sb/cb)*(s.angular_rate.x*ca-s.angular_rate.y*sa)
        +(air.y*acceleration.x-air.x*acceleration.y)/std::max(1e-6,air.x*air.x+air.y*air.y);
    double yaw_acceleration=(-p.k_beta*s.beta-p.k_r*beta_rate
        -roll_acceleration*sa-alpha_rate*(s.angular_rate.x*ca-s.angular_rate.y*sa))/safe_ca
        +std::clamp(u.pedal,-1.,1.)*high_alpha_scale*p.pedal_rate/p.tau_yaw;
    if(s.damage.changed())yaw_acceleration*=fin_authority;
    // Released stick should damp alpha change, not oppose the pitch rate of
    // the flight path itself. Preserve the measured full-stick pull response.
    const double neutral=p.neutral_stick_width>0&&!s.weight_on_wheels
        ?std::clamp(1-std::abs(stick)/p.neutral_stick_width,0.,1.):0;
    // Released-stick trim needs stronger load-error feedback than the smooth
    // full-stick onset. Keep the selected onset values at commanded input.
    const double trim_gain=p.positive_load_limit>0?1.2*neutral:0.;
    // Keep candidate 2's measured ground pitch response through liftoff.
    const double wp=s.weight_on_wheels?3.0538127212911865:p.wp;
    const double kn=s.weight_on_wheels?1.6359128355278652:p.kn;
    const double damping=s.weight_on_wheels?15.21395727316683:p.pitch_damping;
    // Linear short period of this law: alpha' = q - Za*alpha, with load Ln*alpha. Its frequency
    // squared is Za*wp + Za*damping*(1-neutral) + (kn+trim_gain)*Ln, and twice the damping ratio
    // times the frequency is Za + wp + damping. Add the damping that reaches the target ratio.
    double damping_total=damping;
    if(p.released_damping_ratio>0&&neutral>0) {
        const double load_per_rad=pressure*p.area_m2*sample(p.cla,mach)/(s.mass*gravity);
        const double z_alpha=gravity*load_per_rad/speed;
        const double omega=std::sqrt(std::max(0.,z_alpha*wp+z_alpha*damping*(1-neutral)+(kn+trim_gain)*load_per_rad));
        damping_total+=neutral*std::max(0.,2*p.released_damping_ratio*omega-z_alpha-wp-damping);
    }
    double pitch_acceleration=wp*(pitch_rate-s.angular_rate.z)+(kn+trim_gain)*(command-s.normal_g)
        -damping_total*(s.angular_rate.z-neutral*path_rate);
    double pitch_power=p.control_power_per_pa.z*pressure;
    if(p.alpha_guard_gain>0&&!s.weight_on_wheels) {
        // Active protection: anticipate the boundary using alpha rate, then
        // explicitly demand nose-down acceleration whenever above the limit.
        double guard=p.alpha_guard_gain*(p.alpha_feedback_s_inv*(limit-s.alpha)-alpha_rate);
        if(s.alpha>limit) guard=std::min(guard,-p.alpha_guard_gain*(s.alpha-limit));
        if(guard<pitch_acceleration) {
            o.alpha_limiter_active=true;
            pitch_acceleration=guard;
            pitch_power*=1+p.alpha_guard_power_gain*sa*sa;
        }
    }
    if(p.positive_load_limit>0&&!s.weight_on_wheels) {
        // Bound the measured load, not just the pilot's command. Predict the
        // load from the local lift slope over the short control response.
        // Leave the calibrated 350-knot pull below the 8 g boundary intact.
        const double load_slope=std::max(1.,pressure*p.area_m2*sample(p.cla,mach)/(s.mass*gravity));
        const double before_limit=pitch_acceleration;
        const double predicted_load=s.normal_g+.05*load_slope*alpha_rate;
        if(predicted_load>p.positive_load_limit)
            pitch_acceleration=std::min(pitch_acceleration,20*((p.positive_load_limit-s.normal_g)/(.05*load_slope)-alpha_rate));
        if(predicted_load<p.negative_load_limit)
            pitch_acceleration=std::max(pitch_acceleration,20*((p.negative_load_limit-s.normal_g)/(.05*load_slope)-alpha_rate));
        o.g_limiter_active=pitch_acceleration!=before_limit;
    }
    o.wanted_acceleration={
       roll_acceleration,
       bounded(yaw_acceleration,p.control_power_per_pa.y*pressure*(1+p.yaw_alpha_power_gain*sa*sa)*fin_authority),
       bounded(pitch_acceleration,pitch_power)};
    const Vec3 momentum={s.inertia.x*s.angular_rate.x,s.inertia.y*s.angular_rate.y,s.inertia.z*s.angular_rate.z};
    o.moment=Vec3{s.inertia.x*o.wanted_acceleration.x,s.inertia.y*o.wanted_acceleration.y,s.inertia.z*o.wanted_acceleration.z}+cross(s.angular_rate,momentum);
    o.moment=o.moment+wing_moment;
    if(!s.weight_on_wheels && u.main_gear_left_minus_right!=0.) {
        // The existing gear drag allocates one third to each post. The deployed
        // main axle centres in phase-d2-ground-mechanics.json are 4.435857 m apart.
        constexpr double half_main_track_m=2.2179285;
        const double differential_drag=pressure*p.area_m2*p.dcd_gear/3.*
            std::clamp(u.main_gear_left_minus_right,-1.,1.);
        o.moment=o.moment+cross({0,0,-half_main_track_m},along*(-differential_drag));
    }
    o.force={bounded(o.force.x,p.force_bound_n),bounded(o.force.y,p.force_bound_n),bounded(o.force.z,p.force_bound_n)};
    o.moment={bounded(o.moment.x,p.moment_bound_nm),bounded(o.moment.y,p.moment_bound_nm),bounded(o.moment.z,p.moment_bound_nm)};
    o.load_command=command;o.dynamic_pressure=pressure;
    o.valid=finite(o.force)&&finite(o.moment)&&finite(o.wanted_acceleration)
       &&std::isfinite(o.lift)&&std::isfinite(o.drag)&&std::isfinite(o.load_command)&&std::isfinite(o.dynamic_pressure);
    if(!o.valid) return {};
    return o;
}
// Rate-limited presentation only; this state never enters evaluate().
inline double surface_position(double previous,double command,double gain,double rate,double dt) {
    if(!std::isfinite(previous)||!std::isfinite(command)||!std::isfinite(gain)
       ||!std::isfinite(rate)||!std::isfinite(dt)||dt<0||rate<0) return 0;
    return std::clamp(previous+std::clamp(command*gain-previous,-rate*dt,rate*dt),-1.,1.);
}
} // namespace f23b::flight_core

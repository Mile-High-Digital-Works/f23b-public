// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge.cpp"
#include <cstdlib>
#include <cmath>
#include <limits>
#include <numbers>
#include <cstdio>

void require(bool ok) { if (!ok) std::abort(); }
float brake{};
float right_flap=.75f,left_flap=.75f;
float right_slat=.125f,left_slat=.625f;
double native_nose_yaw{};
double nose_self_attitude{};
void test_native_draw(float* a, std::size_t n) {
    if (a) for (std::size_t i = 0; i < n; ++i) a[i] = .75f;
    if (a && n > 9) a[9]=right_flap;
    if (a && n > 10) a[10]=left_flap;
    if (a && n > 14) { a[13]=right_slat; a[14]=left_slat; }
    if (a && n > 21) a[21]=brake;
}
double test_native_shake() { return .8; }
double left_moment{}, right_moment{};
double test_native_parameter(unsigned index) {
    if (index == ED_FM_SUSPENSION_1_RELATIVE_BRAKE_MOMENT) return left_moment;
    if (index == ED_FM_SUSPENSION_2_RELATIVE_BRAKE_MOMENT) return right_moment;
    if (index == ED_FM_SUSPENSION_0_WHEEL_YAW) return native_nose_yaw;
    if (index == ED_FM_SUSPENSION_0_WHEEL_SELF_ATTITUDE) return nose_self_attitude;
    return .5;
}
int main() {
    using Draw = void(*)(float*, std::size_t);
    using Shake = double(*)();
    auto draw = reinterpret_cast<Draw>(f23b_select_callback("ed_fm_set_draw_args_v2",
        reinterpret_cast<FARPROC>(&test_native_draw)));
    auto shake = reinterpret_cast<Shake>(f23b_select_callback("ed_fm_get_shake_amplitude",
        reinterpret_cast<FARPROC>(&test_native_shake)));
    runtime.output.controls = {};
    runtime.output.controls.roll_command = .2;
    std::array<float, 1100> args{};
    draw(args.data(), args.size());
    require(args[13] == .125f && args[14] == .625f);
    require(runtime.leading_edge.right==.125 && runtime.leading_edge.left==.625);
    // Upward travel stops at 3 of the exterior's 31.1 degrees. Smaller values pass through.
    right_slat=-1.f; left_slat=-.05f;
    draw(args.data(), args.size());
    require(std::abs(args[13]*31.1f+3.f)<1e-5f && args[14]==-.05f);
    right_slat=.125f; left_slat=.625f;
    draw(args.data(), args.size());
    require(args[13] == .125f && args[14] == .625f);
    require(runtime.input.flap_extension.left == .75 && runtime.input.flap_extension.right == .75);
    require(args[9] == .75f && args[10] == .75f);
    if (std::abs(args[11]+.175f)>1e-6f || std::abs(args[12]+.575f)>1e-6f) {
        std::fprintf(stderr,"Expected 75%% flap droop with roll, received %f and %f\n",args[11],args[12]);
        return EXIT_FAILURE;
    }
    require(args[15]==0 && args[16]==0 && args[17]==0 && args[18]==0);
    auto& controls=runtime.output.controls;
    controls.roll_command=0;
    controls.pitch_command=.5;
    draw(args.data(),args.size());
    require(args[15]==.5f && args[16]==.5f && args[11]==-.375f && args[12]==-.375f);
    require(args[17]==0 && args[18]==0 && args[13]==.125f && args[14]==.625f);
    controls.pitch_command=0;
    controls.yaw_command=-.5;
    draw(args.data(),args.size());
    require(args[17]==-.5f && args[18]==.5f && args[15]==0 && args[16]==0);
    right_flap=left_flap=0;
    for(double pitch : {-1.,-.5,0.,.5,1.}) for(double lateral : {-1.,-.5,0.,.5,1.}) {
        controls.pitch_command=pitch; controls.roll_command=controls.yaw_command=lateral;
        draw(args.data(),args.size());
        require(args[15]+args[11]==std::clamp(pitch+lateral,-1.,1.));
        require(args[16]+args[12]==std::clamp(pitch-lateral,-1.,1.));
        // Measure the final shaft angle in degrees, including opposed drives
        // whose positive and negative full-scale angles differ substantially.
        const auto check_fin=[&](double pedal,double child_arg,double pitch_negative,double pedal_negative) {
            const double parent_angle=pitch*(pitch>=0 ? 9.186781 : pitch_negative);
            const double pedal_scale=pedal>=0 ? 18.306143 : pedal_negative;
            const double expected=std::clamp(parent_angle+pedal*pedal_scale,-pedal_negative,18.306143);
            const double actual=parent_angle+child_arg*(child_arg>=0 ? 18.306143 : pedal_negative);
            require(std::abs(actual-expected)<.000002);
        };
        check_fin(lateral,args[17],4.247444,8.482302);
        check_fin(-lateral,args[18],4.258524,8.526631);
    }
    right_flap=left_flap=.75f;
    draw(args.data(),args.size());
    for (std::size_t i = 0; i < args.size(); ++i)
        if (i < 11 || (i > 18 && i != 21)) require(args[i] == .75f);
    std::array<float, 10> small{};
    draw(small.data(), small.size());
    for (float a : small) require(a == .75f);
    draw(nullptr, 0);
    require(runtime.input.flap_extension.left == .75 && runtime.input.flap_extension.right == .75);
    runtime.body.weight_on_wheels = false;
    runtime.output.shake_amplitude = 0;
    require(shake() == 0); // unused native FCS's .8 must not shake smooth flight
    runtime.output.shake_amplitude = .35;
    require(shake() == .35); // real independent-model buffet is preserved
    runtime.body.weight_on_wheels = true;
    require(shake() == .8); // native runway/ground effects retained
    // DCS receives the wheelbase-scaled nosewheel angle, and argument 2 shows the same angle.
    using Parameter = double(*)(unsigned);
    auto parameter = reinterpret_cast<Parameter>(f23b_select_callback("ed_fm_get_param",
        reinterpret_cast<FARPROC>(&test_native_parameter)));
    auto check_brakes = [](double left, double right, bool braking) {
        left_moment = left;
        right_moment = right;
        require(native_wheel_braking() == braking);
    };
    check_brakes(0, 0, false);
    check_brakes(.1, .1, false);
    check_brakes(0, .11, true);
    check_brakes(.11, 0, true);
    check_brakes(.5, .9, true);
    check_brakes(std::numeric_limits<double>::quiet_NaN(), .5, true);
    check_brakes(.5, std::numeric_limits<double>::infinity(), true);
    check_brakes(std::numeric_limits<double>::infinity(), 0, false);
    check_brakes(0, 0, false);
    constexpr double degree = std::numbers::pi / 180.0;
    for (double speed : {0., 3.4, 26.}) {
        runtime.body.velocity_body_m_s.x = speed;
        for (double angle : {-75., -12.22, -.01, 0., .01, 12.22, 75.}) {
            native_nose_yaw = angle * degree;
            draw(args.data(), args.size());
            const double applied = parameter(ED_FM_SUSPENSION_0_WHEEL_YAW);
            require(applied == f23b::bridge::nose_wheel_yaw(native_nose_yaw, speed));
            require(std::abs(args[2] * 90.0 * degree - applied) < 1e-6);
        }
    }
    runtime.body.velocity_body_m_s.x = 0;
    nose_self_attitude = 1.;
    draw(args.data(), args.size());
    require(args[2] == .75f); // The host presents the free-caster angle.
    nose_self_attitude = 0.;
    native_nose_yaw = std::numeric_limits<double>::quiet_NaN();
    draw(args.data(), args.size());
    require(args[2] == 0.f && parameter(ED_FM_SUSPENSION_0_WHEEL_YAW)==0.);
    native_nose_yaw = -.12;
    draw(args.data(), args.size());
    require(args[2]<0.f && parameter(ED_FM_SUSPENSION_0_WHEEL_YAW)<0.);
    native_nose_yaw = 0.;
    require(parameter(ED_FM_SUSPENSION_1_WHEEL_YAW) == .5);
    for (std::size_t i = 0; i < args.size(); ++i)
        if (i != 2 && (i < 11 || (i > 18 && i != 21))) require(args[i] == .75f);
    // Check through the resolved draw callback, including the on-ground case.
    for(float position : {0.f,.25f,.5f,.75f,1.f}) {
        brake=position;
        for(double pitch : {-1.,-.99,-.5,0.,.5,.99,1.}) for(double lateral : {-1.,-.99,-.05,0.,.05,.99,1.}) {
            controls.pitch_command=pitch; controls.roll_command=lateral;
            draw(args.data(),args.size());
            const double right=args[15]+args[11],left=args[16]+args[12];
            const double clean_right=std::clamp(pitch+lateral,-1.,1.);
            const double clean_left=std::clamp(pitch-lateral,-1.,1.);
            require(std::abs(right-left-(clean_right-clean_left))<1e-6);
            require(std::abs(right)<=1.000001 && std::abs(left)<=1.000001);
            require(std::abs(args[11])<=1.f && std::abs(args[12])<=1.f);
            require(args[9]==.75f+.25f*brake && args[10]==args[9] && args[21]==brake);
            if(pitch==0 && lateral==0) require(std::abs(right-(.77983*brake-.375*(1-brake)))<.0001 && right==left);
        }
    }
    controls={};
    // Watch both sides as a single native flap extends or retracts. The brake
    // fades the droop continuously, including if direction changes partway.
    constexpr double brake_up=19.6745/25.2293;
    for(float extension : {0.f,.5f,1.f,.25f,0.f}) for(bool extend_right : {true,false}) {
        right_flap=extend_right?extension:0.f;
        left_flap=extend_right?0.f:extension;
        for(float position : {0.f,.4999f,.5f,.5001f,.3f,1.f,.7f,0.f}) {
            brake=position;
            draw(args.data(),args.size());
            require(std::abs(args[11]-(brake_up*brake-.5*(1.-brake)*right_flap))<1e-6);
            require(std::abs(args[12]-(brake_up*brake-.5*(1.-brake)*left_flap))<1e-6);
        }
    }

    // Exercise the actual airborne model and the selected head-shake callback.
    own_ed_fm_hot_start_in_air();
    const auto buffet=[&](double alpha_deg,double knots) {
        const double alpha=alpha_deg*degree;
        const double speed=knots/f23b::flight_core::knots_per_m_s;
        runtime.body.velocity_body_m_s={speed*std::cos(alpha),-speed*std::sin(alpha),0};
        runtime.body.angle_of_attack_rad=alpha;
        own_ed_fm_simulate(.01);
        return shake();
    };
    const double approach=buffet(11.36,150),onset=buffet(20,250),mid=buffet(35,250);
    const double limit=buffet(50,250),slow=buffet(50,75);
    std::printf("Airborne shake: approach %.6f, 20/35/50 deg %.6f/%.6f/%.6f, 50 deg at 75 KIAS %.6f\n",
                approach,onset,mid,limit,slow);
    if(approach!=0 || onset!=0 || std::abs(mid-.03)>1e-10 || std::abs(limit-.06)>1e-10 ||
       std::abs(slow-.03)>1e-10) return EXIT_FAILURE;
    double previous=onset;
    for(int alpha=21;alpha<=50;++alpha) {
        const double current=buffet(alpha,250);
        require(current>previous && current<=.06);
        require(buffet(-alpha,250)==current);
        previous=current;
    }
    require(buffet(65,250)==limit && buffet(2,600)==0);
    require(buffet(50,0)==0 && buffet(50,150)==limit);
    runtime.body.wind_body_m_s=runtime.body.velocity_body_m_s;
    own_ed_fm_simulate(.01);
    require(shake()==0);
    runtime.body.wind_body_m_s={};
    require(buffet(35,250)==mid);
    ed_fm_suspension_info contact{};
    contact.struct_compression=.1;
    own_ed_fm_suspension_feedback(1,&contact);
    own_ed_fm_simulate(.01);
    require(shake()==.8 && runtime.output.shake_amplitude==0);
    contact.struct_compression=0;
    own_ed_fm_suspension_feedback(1,&contact);
    require(buffet(5,175)==0 && buffet(35,250)==mid);
    own_ed_fm_release();
    require(shake()==0);
    own_ed_fm_hot_start_in_air();
    require(shake()==0);
}

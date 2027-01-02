// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge.cpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
int calls{},last_id{};
float last_value{};
float pedal{};
bool caster{},held_left{},held_right{};
void record_command(int id,float value) {
    ++calls;last_id=id;last_value=value;
    if(id==2003)pedal=value;
    if(id==201||id==202)held_left=id==201;
    if(id==203||id==204)held_right=id==203;
}
double steering_parameter(unsigned id) {
    if(id==ED_FM_SUSPENSION_0_WHEEL_SELF_ATTITUDE)return caster?1.:0.;
    if(id==ED_FM_SUSPENSION_0_WHEEL_YAW)return .5*pedal;
    return 0.;
}
void host_draw(float* args,std::size_t) { args[2]=.375f; }
void check(bool condition,const char* message) {
    if(!condition) { std::cerr<<message<<'\n';std::exit(EXIT_FAILURE); }
}
}

int main() {
    static_assert(kCenterAxesCommand==9091); // keyboard/default.lua
    const auto command=reinterpret_cast<decltype(&own_ed_fm_set_command)>(
        f23b_select_callback("ed_fm_set_command",reinterpret_cast<FARPROC>(&record_command)));
    own_ed_fm_hot_start_in_air();
    const auto& i=runtime.input;
    command(2001,.375f);command(2002,-.625f);command(2003,.5f);
    command(2005,-.5f);command(2006,.5f);
    check(calls==5&&last_id==2006&&last_value==.5f,"ordinary inputs must reach native");
    for(int second=0;second<60;++second)own_ed_fm_simulate(1.);
    for(float v:{0.f,-1.f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()})
        command(kCenterAxesCommand,v);
    check(calls==5&&i.pitch==.375&&i.roll==-.625&&i.yaw==-.5,
          "silence, releases and invalid values must retain steady axes");
    check(i.throttle_left==.75&&i.throttle_right==.25,"steady split throttles must hold");
    command(1032,1.f);
    command(kCenterAxesCommand,1.f);
    check(pedal==0.f,"recovery must neutralize the native pedal input");
    check(calls==8&&last_id==1034&&last_value==1.f,"neutral pedal and throttle stop must reach native");
    own_ed_fm_simulate(.25);
    check(i.pitch==0&&i.roll==0&&i.yaw==0,"explicit recovery must center all axes");
    check(i.throttle_left==.75&&i.throttle_right==.25,"recovery must freeze both throttle positions");
    command(193,1);command(195,1);command(197,1);command(201,1);
    command(kCenterAxesCommand,1);
    command(196,1);command(197,1);command(201,1);
    check(i.pitch==0&&i.roll==-1&&i.yaw==1,"clear stale keys and accept fresh keyboard input");
    command(2001,-.25f);command(2002,.5f);command(2003,-.75f);
    command(198,1);command(202,1);
    check(i.pitch==-.25&&i.roll==.5&&i.yaw==.75,"fresh analog input must survive stale releases");
    own_ed_fm_hot_start();
    native_parameter=steering_parameter;
    native_draw=host_draw;
    std::array<float,256> args{};
    for(bool free_cast:{false,true})for(float direction:{-.5f,0.f,.5f}) {
        caster=free_cast;
        command(2005,-.5f);command(2006,.5f);
        command(2003,direction);
        command(kCenterAxesCommand,0.f);
        check(pedal==direction,"release cannot change native pedals");
        command(kCenterAxesCommand,1.f);
        draw_native(args.data(),args.size());
        check(parameter(ED_FM_SUSPENSION_0_WHEEL_YAW)==0.,"stale native steering");
        check(args[2]==(caster?.375f:0.f),"preserve free caster or show neutral steering");
        check(i.yaw==0.&&!i.analog_yaw&&i.throttle_left==.75&&i.throttle_right==.25,
              "native centering must preserve adapter state and split throttles");
        command(2003,.25f);
        check(parameter(ED_FM_SUSPENSION_0_WHEEL_YAW)>0.&&i.yaw==-.25,"fresh pedal input");
    }
    command(201,1.f);command(203,1.f);
    command(kCenterAxesCommand,1.f);
    check(!held_left&&!held_right,"release both held rudder keys");
    // Key-down is still latched in the host when analog pedals take over.
    for(int key:{201,203}) {
        command(key,1.f);
        command(2003,.25f);
        check(i.analog_yaw && i.yaw==-.25,"analog takeover");
        command(kCenterAxesCommand,1.f);
        check(!held_left&&!held_right,"analog event lost a held native rudder key");
        command(2003,-.25f);
        command(key+1,1.f);
        check(i.analog_yaw&&i.yaw==.25,"late key-up disturbed fresh pedal input");
        const int before=calls;
        command(kCenterAxesCommand,1.f);
        check(calls==before+2,"already released key must not be released twice");
    }
    command(2004,1);
    check(i.throttle_left==0&&i.throttle_right==0,"combined throttle remains available");
    // Held throttle keys move the levers they name: both, left only, right only.
    const auto close=[](double a,double b){return std::abs(a-b)<1e-9;};
    command(1032,1.f);own_ed_fm_simulate(1.);command(1034,1.f);own_ed_fm_simulate(1.);
    check(close(i.throttle_left,.2)&&close(i.throttle_right,.2),"both-lever keys must move both levers and stop");
    command(1035,1.f);own_ed_fm_simulate(1.);command(1037,1.f);own_ed_fm_simulate(1.);
    check(close(i.throttle_left,.4)&&close(i.throttle_right,.2),"left-lever keys must move the left lever only");
    command(1038,1.f);own_ed_fm_simulate(.5);command(1040,1.f);own_ed_fm_simulate(1.);
    check(close(i.throttle_left,.4)&&close(i.throttle_right,.3),"right-lever keys must move the right lever only");
    command(1036,1.f);command(1039,1.f);own_ed_fm_simulate(.5);
    check(close(i.throttle_left,.3)&&close(i.throttle_right,.2),"decrease keys must lower each lever");
    command(1034,1.f);own_ed_fm_simulate(1.);
    check(close(i.throttle_left,.3)&&close(i.throttle_right,.2),"the both-lever stop must stop each lever");
    // An axis takes over its own lever and leaves the other lever's held key alone.
    command(1035,1.f);command(1038,1.f);command(2005,0.f);own_ed_fm_simulate(.5);
    check(close(i.throttle_left,.5)&&close(i.throttle_right,.3),"a lever axis must end that lever's key movement only");
    command(kCenterAxesCommand,1.f);own_ed_fm_simulate(1.);
    check(close(i.throttle_left,.5)&&close(i.throttle_right,.3),"recovery must stop each lever's key movement");
}

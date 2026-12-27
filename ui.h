#pragma once
#include "imgui.h"
#include <array>
#include <cstdint>

enum class Action { None, Minimize, Close, Pin };
enum class State { Ready, Running, Done };
struct Interface {
    std::array<ImTextureID,5> texture{};
    ImFont *regular{}, *semibold{};
    float scale=1, dt=0, time=0, elapsed=0, progress=0, panel=0, gear=0;
    float px=0, py=0, change=1, statusAge=1;
    std::array<float,3> mix{1,0,0};
    std::array<float,12> hover{}, press{};
    std::array<bool,4> options{true,true,false,false};
    std::array<float,4> switches{1,1,0,0};
    bool settings=false, animating=true;
    int selected=0;
    double startTime=0;
    State state=State::Ready;
    struct Mote { float x,y,size,speed; };
    std::array<Mote,84> motes{};
    void init();
    Action frame(double now, float delta);
    void go(State target,double now);
    void select(int item,double now);
    void background();
    void home(float alpha, float y, double now);
    Action preferences(float alpha,float y);
    bool button(int id,float x,float y,float w,float h,bool active=true);
    float follow(float value,float target,float speed);
};


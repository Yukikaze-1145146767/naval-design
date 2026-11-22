#include "naval/stability.hpp"
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
using namespace naval;
Design box(){Design d;d.hull.stations={{0,{{0,5},{10,5}}},{100,{{0,5},{10,5}}}};d.weights={{"load",5125000,50,0,4}};return d;}
void near(double a,double b,double tol){if(!std::isfinite(a)||std::abs(a-b)>tol)throw std::runtime_error("expected "+std::to_string(b)+", got "+std::to_string(a));}
int main(){int failures=0;auto test=[&](const char* name,auto fn){try{fn();std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failures;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    test("wall-sided box exact finite heel",[]{auto d=box();for(double angle:{5.,10.,20.,30.}){
        double phi=angle*std::numbers::pi/180;auto p=heel_point(d,angle);
        double expected=(1.0/6+5.0/6*std::tan(phi)*std::tan(phi))*std::sin(phi);
        near(p.gz_m,expected,1e-10);near(p.volume_m3,5000,1e-8);if(p.deck_edge_immersed)throw std::runtime_error("premature deck immersion");}});
    test("small-angle derivative equals uncorrected GM",[]{auto d=box();double angle=0.001;auto p=heel_point(d,angle);near(p.gz_m/(angle*std::numbers::pi/180),1.0/6,1e-8);});
    test("closed rectangular hull at ninety degrees",[]{auto p=heel_point(box(),90);near(p.gz_m,1,1e-9);near(p.tcb_m,2.5,1e-9);near(p.kb_m,5,1e-9);if(!p.deck_edge_immersed)throw std::runtime_error("deck immersion not marked");});
    test("heel sign and lateral weight shift",[]{auto d=box();auto a=heel_point(d,20),b=heel_point(d,-20);near(a.gz_m,-b.gz_m,1e-10);d.weights[0].y_m=0.5;auto c=heel_point(d,20);near(a.gz_m-c.gz_m,0.5*std::cos(20*std::numbers::pi/180),1e-10);});
    test("curve mass balance and deck edge",[]{auto points=stability_curve(box());if(points.size()!=19)throw std::runtime_error("incomplete curve");for(const auto& p:points){near(p.mass_residual_kg,0,1e-5);if(p.angle_deg>=45&&!p.deck_edge_immersed)throw std::runtime_error("missing deck edge marker");}});
    test("Wigley longitudinal and vertical refinement",[]{auto d=box();d.weights={{"load",4000000,60,0,4}};d.hull=make_wigley(120,16,10,21,11);double a=heel_point(d,20).gz_m;d.hull=make_wigley(120,16,10,81,41);double b=heel_point(d,20).gz_m;d.hull=make_wigley(120,16,10,161,81);double c=heel_point(d,20).gz_m;if(std::abs(b-c)>=std::abs(a-c))throw std::runtime_error("no grid convergence");near(b,c,0.003);});
    test("opening downflooding analytical box",[]{auto d=box();d.openings={{"starboard sill",50,5,7.5}};auto a=analyze_stability(d);
        if(!a.downflooding_angle_deg)throw std::runtime_error("opening not detected");
        near(*a.downflooding_angle_deg,std::atan(0.5)*180/std::numbers::pi,1e-6);
        near(a.bracket_start_deg,25,0);near(a.bracket_end_deg,30,0);
        if(a.points[6].immersed_openings.size()!=1||!a.points[5].immersed_openings.empty())throw std::runtime_error("incorrect opening names");});
    test("opening already immersed at zero heel",[]{auto d=box();d.openings={{"low sill",50,0,4}};auto a=analyze_stability(d);if(!a.downflooding_angle_deg)throw std::runtime_error("no zero angle flooding");near(*a.downflooding_angle_deg,0,0);});
    test("absent and high openings have no invented angle",[]{auto d=box();if(analyze_stability(d).downflooding_angle_deg)throw std::runtime_error("invented flooding");d.openings={{"port upper sill",50,-5,12}};if(analyze_stability(d).downflooding_angle_deg)throw std::runtime_error("uphill opening flooded");});
    return failures?1:0;
}

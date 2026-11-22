#include "naval/strength.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace naval;
Design box(){Design d;d.hull.stations={{0,{{0,5},{10,5}}},{100,{{0,5},{10,5}}}};d.weights={{"load",5125000,50,0,4}};return d;}
void near(double a,double b,double t){if(!std::isfinite(a)||std::abs(a-b)>t)throw std::runtime_error("expected "+std::to_string(b)+", got "+std::to_string(a));}
int main(){int failures=0;auto test=[&](const char* name,auto fn){try{fn();std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failures;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    test("uniform buoyancy centre concentrated load analytical",[]{auto d=box();auto r=longitudinal_loads(d);double force=5125000*9.80665;
        near(r.sampled_max_abs_shear_n,force/2,1e-6);near(r.sampled_max_abs_bending_nm,force*100/8,1e-4);
        int n=0;for(auto p:r.points)if(p.x_m==50){near(p.shear_n,p.before_point_load?force/2:-force/2,1e-6);near(p.bending_moment_nm,-force*100/8,1e-4);++n;}
        if(n!=2)throw std::runtime_error("point load jump missing");near(r.end_shear_residual_n,0,1e-6);near(r.end_moment_residual_nm,0,1e-4);});
    test("uniform weight cancels uniform buoyancy",[]{auto d=box();d.weights[0].length_m=100;auto r=longitudinal_loads(d);near(r.sampled_max_abs_shear_n,0,1e-6);near(r.sampled_max_abs_bending_nm,0,1e-4);});
    test("distributed weight agrees with exact partial mass",[]{auto d=box();d.weights[0].length_m=40;auto r=longitudinal_loads(d);for(auto p:r.points)if(p.x_m==40)near(p.weight_mass_kg,5125000.0/4,1e-6);});
    test("trimmed body closes force and moment",[]{auto d=box();d.weights[0].x_m=52;auto r=longitudinal_loads(d);near(r.end_shear_residual_n,0,0.001);near(r.end_moment_residual_nm,0,0.1);if(r.trim.slope<=0)throw std::runtime_error("missing trim");});
    test("longitudinal translation invariance",[]{auto d=box();auto a=longitudinal_loads(d);for(auto& s:d.hull.stations)s.x_m+=1000;d.weights[0].x_m+=1000;auto b=longitudinal_loads(d);near(a.sampled_max_abs_bending_nm,b.sampled_max_abs_bending_nm,1e-4);});
    test("outboard load span rejected",[]{auto d=box();d.weights[0].length_m=110;bool rejected=false;try{longitudinal_loads(d);}catch(const std::invalid_argument&){rejected=true;}if(!rejected)throw std::runtime_error("unsupported span accepted");});
    return failures?1:0;
}

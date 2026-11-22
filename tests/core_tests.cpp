#include "naval/core.hpp"
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace naval;
void near(double actual,double expected,double tolerance=1e-7) {
    if(!std::isfinite(actual)||std::abs(actual-expected)>tolerance)
        throw std::runtime_error("Expected "+std::to_string(expected)+", got "+std::to_string(actual));
}
void rejects(const std::function<void()>& f) {
    bool failed=false; try {f();} catch(const std::invalid_argument&) {failed=true;}
    if(!failed) throw std::runtime_error("Invalid input was accepted");
}
Design box() {
    Design d; d.hull.stations={{0,{{0,5},{10,5}}},{100,{{0,5},{10,5}}}};
    d.weights={{"Mass",5125000,50,0,4}}; return d;
}
int main() {
    int failed=0;
    auto test=[&](const char* name,auto fn) {
        try {fn();std::cout<<"PASS "<<name<<'\n';}
        catch(const std::exception& e) {++failed;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}
    };
    test("box hydrostatics analytical",[]{auto h=hydrostatics(box().hull,5);
        near(h.volume_m3,5000);near(h.kb_m,2.5);near(h.lcb_m,50);near(h.lcf_m,50);
        near(h.waterplane_area_m2,1000);near(h.transverse_second_moment_m4,100*1000.0/12);
        near(h.longitudinal_second_moment_m4,10*1000000.0/12,1e-6);near(h.wetted_area_m2,2100);});
    test("equilibrium and initial stability",[]{auto r=evaluate(box());near(r.draught_m,5);near(r.mass_residual_kg,0,1e-6);
        near(r.gm_transverse_m,1.0/6);near(r.trim_moment_nm,0,1e-5);});
    test("free surface correction",[]{auto d=box();d.tanks={{"Oil",850,100}};
        auto r=evaluate(d);near(r.free_surface_correction_m,85000.0/5125000);near(r.gm_transverse_m,1.0/6-85000.0/5125000);});
    test("triangular section analytical",[]{Hull h{{{0,{{0,0},{10,5}}},{100,{{0,0},{10,5}}}}};
        auto r=hydrostatics(h,4);near(r.volume_m3,800);near(r.kb_m,8.0/3);near(r.waterplane_area_m2,400);
        near(r.wetted_area_m2,200*std::sqrt(20.0)+16);});
    test("Wigley mesh convergence",[]{double expected=4.0/9*120*16*10;
        auto coarse=hydrostatics(make_wigley(120,16,10,21,11),10);
        auto fine=hydrostatics(make_wigley(120,16,10,81,41),10);
        if(std::abs(fine.volume_m3-expected)>=std::abs(coarse.volume_m3-expected)) throw std::runtime_error("No convergence");
        near(fine.volume_m3,expected,expected*0.001);near(fine.kb_m,6.25,0.003);near(fine.lcb_m,60);});
    test("weight moments",[]{auto d=box();d.weights={{"A",2562500,40,1,3},{"B",2562500,60,-1,5}};
        auto r=evaluate(d);near(r.lcg_m,50);near(r.tcg_m,0);near(r.kg_m,4);});
    test("CG shift leaves geometry unchanged",[]{auto d=box();auto a=evaluate(d);d.weights[0].z_m+=1;auto b=evaluate(d);
        near(a.draught_m,b.draught_m);near(a.gm_transverse_m-b.gm_transverse_m,1);});
    test("longitudinal translation invariance",[]{auto d=box();auto a=evaluate(d);
        for(auto& s:d.hull.stations)s.x_m+=200;d.weights[0].x_m+=200;auto b=evaluate(d);
        near(b.hydro.lcb_m-a.hydro.lcb_m,200);near(a.gm_longitudinal_m,b.gm_longitudinal_m,1e-8);});
    test("zero speed",[]{auto d=box();d.speed_knots=0;auto r=evaluate(d);near(r.friction_resistance_n,0);near(r.friction_effective_power_w,0);});
    test("ITTC independent numerical reference",[]{auto d=box();d.speed_knots=10.0*3600/1852;d.kinematic_viscosity_m2_s=1e-6;
        auto r=evaluate(d);near(r.reynolds_number,1e9,1);near(r.friction_resistance_n,164732.14285714287,1e-6);});
    test("overloaded hull rejected",[]{auto d=box();d.weights[0].mass_kg=10250000;rejects([&]{evaluate(d);});});
    test("negative weight rejected",[]{auto d=box();d.weights[0].mass_kg=-1;rejects([&]{evaluate(d);});});
    test("invalid grid rejected",[]{auto d=box();d.hull.stations[1].x_m=0;rejects([&]{evaluate(d);});});
    test("NaN rejected",[]{auto d=box();d.water_density_kg_m3=std::numeric_limits<double>::quiet_NaN();rejects([&]{evaluate(d);});});
    test("invalid speed rejected",[]{auto d=box();d.speed_knots=-1;rejects([&]{evaluate(d);});});
    test("unstable condition explicitly reported",[]{auto d=box();d.weights[0].z_m=10;auto r=evaluate(d);
        if(r.gm_transverse_m>=0||r.warnings.size()<4)throw std::runtime_error("Instability not reported");});
    test("zero immersion",[]{auto r=hydrostatics(box().hull,0);near(r.volume_m3,0);near(r.wetted_area_m2,0);});
    test("parametric hull matches design coefficients",[]{HullParameters p;auto h=make_parametric_hull(p);auto r=hydrostatics(h,p.design_draught_m);
        near(r.volume_m3,p.length_m*p.beam_m*p.design_draught_m*p.block_coefficient,1e-6);
        near(r.lcb_m,p.length_m/2,1e-8);
        const auto& mid=h.stations[h.stations.size()/2];double area=0;
        for(std::size_t i=1;i<mid.offsets.size();++i){auto a=mid.offsets[i-1],b=mid.offsets[i];if(b.z_m<=p.design_draught_m)area+=(b.z_m-a.z_m)*(a.half_breadth_m+b.half_breadth_m);}
        near(area/(p.beam_m*p.design_draught_m),p.midship_coefficient,1e-10);
        Design d;d.hull=h;d.weights={{"target",r.volume_m3*1025,r.lcb_m,0,5}};near(evaluate(d).draught_m,p.design_draught_m,1e-8);});
    test("parametric transom and asymmetry",[]{HullParameters p;p.transom_fraction=0.3;p.entrance_fraction=0.5;p.run_fraction=0.3;auto h=make_parametric_hull(p);auto r=hydrostatics(h,6);
        near(r.volume_m3,120*16*6*0.55,1e-6);near(h.stations.back().offsets[40].half_breadth_m,2.4,1e-9);
        if(r.lcb_m<=60)throw std::runtime_error("Asymmetric stern did not shift buoyancy aft");});
    test("parametric invalid constraints rejected",[]{HullParameters p;p.block_coefficient=0.99;rejects([&]{make_parametric_hull(p);});p=HullParameters{};p.entrance_fraction=0.7;p.run_fraction=0.7;rejects([&]{make_parametric_hull(p);});});
    test("parametric impossible fullness rejected",[]{HullParameters p;p.entrance_fraction=0.05;p.run_fraction=0.05;p.block_coefficient=0.3;rejects([&]{make_parametric_hull(p);});});
    test("free trim rectangular box exact finite angle",[]{auto d=box();
        // Exact integration for a rectangular prism with d=5, slope=0.02.
        const double s=0.02,kb=2.5+s*s*10000/120,lcb=50+s*10000/60;
        d.weights[0].x_m=lcb+s*(kb-4);
        auto r=evaluate(d);if(!r.trim)throw std::runtime_error(r.trim_status);auto t=*r.trim;
        near(t.slope,s,1e-10);near(t.forward_draught_m,4,1e-8);near(t.aft_draught_m,6,1e-8);
        near(t.lcb_m,lcb,1e-8);near(t.kb_m,kb,1e-8);near(t.mass_residual_kg,0,1e-5);near(t.moment_residual_nm,0,0.01);
        if(!t.longitudinally_stable)throw std::runtime_error("Stable prism marked unstable");});
    test("free trim reflected loading and translation",[]{auto d=box();d.weights[0].x_m=52;auto a=evaluate(d);d.weights[0].x_m=48;auto b=evaluate(d);
        if(!a.trim||!b.trim)throw std::runtime_error("No trim solution");near(a.trim->slope,-b.trim->slope,1e-10);
        for(auto& s:d.hull.stations)s.x_m+=1000;d.weights[0].x_m+=1000;auto c=evaluate(d);
        if(!c.trim)throw std::runtime_error(c.trim_status);near(c.trim->slope,b.trim->slope,1e-10);near(c.trim->lcb_m,b.trim->lcb_m+1000,1e-8);});
    test("free trim cannot fabricate an out of hull solution",[]{auto d=box();rejects([&]{solve_trim(d.hull,5125000,1025,10000,4,5);});});
    test("free trim crosses vertical grid levels",[]{auto d=box();d.hull.stations[0].offsets={{0,5},{4.5,5},{5,5},{5.5,5},{10,5}};d.hull.stations[1].offsets=d.hull.stations[0].offsets;d.weights[0].x_m=52;
        auto a=evaluate(d);auto plain=box();plain.weights[0].x_m=52;auto b=evaluate(plain);
        if(!a.trim||!b.trim)throw std::runtime_error("No solution across levels");near(a.trim->slope,b.trim->slope,1e-10);});
    test("free trim triangular prism analytical sink and moment",[]{
        Design d;d.hull.stations={{0,{{0,0},{10,5}}},{100,{{0,0},{10,5}}}};
        double mean=4,s=0.02,q=mean*mean+s*s*10000/12;
        double volume=50*q,lcb=50+mean*s*10000/(6*q),kb=(2.0/3)*(mean*mean*mean+mean*s*s*10000/4)/q;
        d.weights={{"mass",1025*volume,lcb+s*(kb-3),0,3}};
        auto r=evaluate(d);if(!r.trim)throw std::runtime_error(r.trim_status);
        near(r.trim->mid_draught_m,mean,1e-9);near(r.trim->slope,s,1e-10);near(r.trim->kb_m,kb,1e-9);near(r.trim->lcb_m,lcb,1e-9);
        if(std::abs(r.draught_m-r.trim->mid_draught_m)<0.01)throw std::runtime_error("Missing trim-induced change of immersion");});
    return failed?1:0;
}

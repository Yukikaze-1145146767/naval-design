#include "naval/core.hpp"
#include <cmath>
#include <iostream>
#include <functional>
#include <stdexcept>
using namespace naval;
void near(double a,double b,double tol) {if(!std::isfinite(a)||std::abs(a-b)>tol)throw std::runtime_error("expected "+std::to_string(b)+", got "+std::to_string(a));}
void reject(const std::function<void()>& f) {bool rejected=false;try{f();}catch(const std::invalid_argument&){rejected=true;}if(!rejected)throw std::runtime_error("invalid input accepted");}
ResistanceHull paper_hull(){return {205,32,10,37500,0.98,0.75,-0.75,7381.45,16};}
ResistanceSettings paper_settings(){ResistanceSettings s;s.enabled=true;s.stern_coefficient=10;s.appendage_area_m2=50;s.appendage_factor=1.5;s.bulb_area_m2=20;s.bulb_center_z_m=4;return s;}
int main() {
    int failures=0;auto test=[&](const char* name,auto fn){try{fn();std::cout<<"PASS "<<name<<'\n';}catch(const std::exception& e){++failures;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}};
    test("1982 paper published numerical example",[]{auto h=paper_hull();auto s=paper_settings();auto r=holtrop_1982(h,s,25);
        near(holtrop_wetted_area(h,20),7381.45,0.1);near(r.form_factor,1.156,0.001);near(r.entrance_angle_deg,12.08,0.03);
        near(r.friction_n/1000,869.63,1.5);near(r.appendage_n/1000,8.83,0.03);
        near(r.wave_n/1000,557.11,1.5);near(r.bulb_n/1000,0.049,0.002);near(r.transom_n,0,1e-9);
        // Printed CA formula and listed S give 220.57223 kN, whereas the paper table says
        // 221.98 kN. Preserve the formula; record this discrepancy instead of tuning it.
        near(r.correlation_n/1000,220.572230,0.000001);
        near(r.correlation_n/1000,221.98,1.5);near(r.total_n/1000,1793.26,3);near(r.effective_kw,23063,40);
        std::cout<<"REFERENCE total_kN="<<r.total_n/1000<<" wave_kN="<<r.wave_n/1000<<" effective_kW="<<r.effective_kw<<'\n';});
    test("zero speed and absent bulb",[]{auto s=paper_settings();s.bulb_area_m2=0;auto r=holtrop_1982(paper_hull(),s,0);near(r.total_n,0,0);near(r.effective_kw,0,0);});
    test("appendage area linearity",[]{auto s=paper_settings();auto a=holtrop_1982(paper_hull(),s,20);s.appendage_area_m2*=2;auto b=holtrop_1982(paper_hull(),s,20);near(b.total_n-a.total_n,a.appendage_n,1e-6);});
    test("high speed requires explicit extrapolation",[]{reject([]{holtrop_1982(paper_hull(),paper_settings(),45);});auto s=paper_settings();s.allow_extrapolation=true;if(holtrop_1982(paper_hull(),s,45).warnings.empty())throw std::runtime_error("missing extrapolation warning");});
    test("invalid hull rejected",[]{auto h=paper_hull();h.waterplane_coefficient=1;reject([&]{holtrop_1982(h,paper_settings(),20);});});
    test("fuel interpolation and transmission losses",[]{Propulsion p;p.installed_shaft_kw=10000;p.transmission_efficiency=0.8;p.auxiliary_kw=100;p.auxiliary_sfc_kg_kwh=0.4;p.fuel_curve={{0,0.8},{1,0.4}};near(fuel_rate(p,5000),3790,1e-8);reject([&]{fuel_rate(p,10001);});});
    test("machinery and fuel participate in displacement",[]{auto d=example_design();auto a=evaluate(d);near(a.mass_kg,6000000,1e-6);d.propulsion.fuel_kg+=100000;auto b=evaluate(d);near(b.mass_kg-a.mass_kg,100000,1e-6);if(b.draught_m<=a.draught_m)throw std::runtime_error("fuel did not increase draught");});
    test("armour mass and moments",[]{auto d=example_design();auto a=evaluate(d);d.armour={{"belt",100,100,7850,60,0,5}};auto b=evaluate(d);near(b.armour_mass_kg,78500,1e-6);near(b.mass_kg-a.mass_kg,78500,1e-6);});
    test("power curve speed root and endurance",[]{auto s=paper_settings();Propulsion p;p.installed_shaft_kw=20000;p.cruise_knots=12;auto r=powering(paper_hull(),s,p,25,1025,1.19e-6);
        if(r.curve.size()!=81||r.speed_is_lower_bound||!r.cruise_feasible)throw std::runtime_error("powering result incomplete");
        auto atRoot=holtrop_1982(paper_hull(),s,r.attainable_speed_knots);near(atRoot.effective_kw*(1+p.sea_margin)/p.propulsive_efficiency,p.installed_shaft_kw,1e-5);
        near(r.endurance_h*r.cruise_fuel_kg_h,p.fuel_kg*(1-p.reserve_fraction),1e-6);near(r.range_nm,r.endurance_h*p.cruise_knots,1e-6);});
    test("infeasible cruise has no fabricated endurance",[]{Propulsion p;p.installed_shaft_kw=1;p.cruise_knots=25;auto r=powering(paper_hull(),paper_settings(),p,20,1025,1.19e-6);if(r.cruise_feasible)throw std::runtime_error("infeasible cruise accepted");near(r.range_nm,0,0);});
    test("invalid fuel curve rejected",[]{Propulsion p;p.fuel_curve={{0,0.5},{0,0.4},{1,0.3}};reject([&]{validate_propulsion(p);});});
    return failures?1:0;
}

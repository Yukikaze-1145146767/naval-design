#include "naval/core.hpp"
#include "historical_cases.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
int main() {
    int failures=0;
    for(const auto& c:historical_cases) {
        try {
            double l=c.l*c.scale,b=c.b*c.scale,t=c.t*c.scale,mass=c.tons*c.kg_per_ton;
            double cb=mass/(1025*l*b*t);
            naval::Design d;d.name=c.name;d.speed_knots=c.speed;
            d.hull=naval::make_parametric_hull({l,b,t*1.6,t,cb,0.98,0.4,0.4,0});
            auto h=naval::hydrostatics(d.hull,t);
            d.weights={{"reference displacement",mass,h.lcb_m,0,t,0}};d.resistance.enabled=true;
            auto r=naval::evaluate(d);
            if(!std::isfinite(r.draught_m)||std::abs(r.draught_m-t)>1e-8||std::abs(r.mass_residual_kg)>0.01)
                throw std::runtime_error("geometry consistency failure");
            if(r.resistance.has_value()!=c.available)throw std::runtime_error(r.resistance_status);
            std::cout<<"PASS "<<c.country<<" / "<<c.name<<" / "<<c.condition
                <<"\n  L="<<l<<" B="<<b<<" T="<<t<<" mass_kg="<<mass<<" Cb="<<cb
                <<" Fn="<<c.speed*1852/3600/std::sqrt(9.80665*l)
                <<" effective_kW="<<(r.resistance?std::to_string(r.resistance->effective_kw):"unavailable")
                <<"\n  length="<<c.length_basis<<" power="<<c.power
                <<" performance_comparison=not_qualified\n  source="<<c.source<<'\n';
        }catch(const std::exception& e){++failures;std::cerr<<"FAIL "<<c.name<<": "<<e.what()<<'\n';}
    }
    return failures?1:0;
}

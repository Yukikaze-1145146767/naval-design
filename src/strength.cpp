#include "naval/strength.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace naval {
LongitudinalLoads longitudinal_loads(const Design& d) {
    auto r=evaluate(d);
    if(!r.trim)throw std::invalid_argument("纵向载荷需要收敛的自由纵倾浮态："+r.trim_status);
    if(std::abs(r.tcg_m)>1e-8)throw std::invalid_argument("当前纵向载荷要求横向重心在中心线上；尚未处理横倾耦合");
    LongitudinalLoads result;result.trim=*r.trim;
    double start=d.hull.stations.front().x_m,end=d.hull.stations.back().x_m,origin=(start+end)/2;
    const double slope=r.trim->slope,cosine=1/std::sqrt(1+slope*slope),gravity=9.80665;
    auto weights=effective_weights(d);std::vector<double> cuts;
    for(int i=0;i<=100;++i)cuts.push_back(start+(end-start)*i/100);
    for(const auto& s:d.hull.stations)cuts.push_back(s.x_m);
    for(const auto& w:weights) {
        double a=w.x_m-w.length_m/2,b=w.x_m+w.length_m/2;
        if(a<start||b>end)throw std::invalid_argument("纵向载荷暂不支持延伸到首末站之外的重量分布");
        cuts.push_back(a);cuts.push_back(b);
    }
    std::sort(cuts.begin(),cuts.end());cuts.erase(std::unique(cuts.begin(),cuts.end()),cuts.end());
    auto buoyancy=buoyancy_prefixes(d.hull,*r.trim,cuts);
    for(std::size_t i=0;i<cuts.size();++i) {
        double x=cuts[i];bool pointLoad=false;
        for(const auto& w:weights)if(w.length_m==0&&w.x_m==x)pointLoad=true;
        auto append=[&](bool before) {
            double mass=0,mx=0,mz=0;
            for(const auto& w:weights) {
                if(w.length_m==0) {
                    if(w.x_m>x||(before&&w.x_m==x))continue;
                    mass+=w.mass_kg;mx+=w.mass_kg*(w.x_m-origin);mz+=w.mass_kg*w.z_m;
                } else {
                    double a=w.x_m-w.length_m/2,b=std::clamp(x,a,a+w.length_m);
                    double partial=w.mass_kg*(b-a)/w.length_m;
                    mass+=partial;mx+=partial*((a+b)/2-origin);mz+=partial*w.z_m;
                }
            }
            const auto& h=buoyancy[i];double net=d.water_density_kg_m3*h.volume_m3-mass;
            double moment=d.water_density_kg_m3*(h.x_moment_m4+slope*h.z_moment_m4)-mx-slope*mz-(x-origin)*net;
            LoadPoint p{x,d.water_density_kg_m3*h.volume_m3,mass,net*gravity*cosine,-slope*net*gravity*cosine,moment*gravity*cosine,before};
            if(!std::isfinite(p.shear_n)||!std::isfinite(p.bending_moment_nm))throw std::invalid_argument("纵向载荷计算溢出");
            result.sampled_max_abs_shear_n=std::max(result.sampled_max_abs_shear_n,std::abs(p.shear_n));
            result.sampled_max_abs_bending_nm=std::max(result.sampled_max_abs_bending_nm,std::abs(p.bending_moment_nm));
            result.points.push_back(p);
        };
        if(pointLoad)append(true);
        append(false);
    }
    result.end_shear_residual_n=result.points.back().shear_n;
    result.end_moment_residual_nm=result.points.back().bending_moment_nm;
    return result;
}
}

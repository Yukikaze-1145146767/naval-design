#include "naval/core.hpp"
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace naval {
Hull make_parametric_hull(const HullParameters& p) {
    for(double v:{p.length_m,p.beam_m,p.depth_m,p.design_draught_m,p.block_coefficient,p.midship_coefficient,p.entrance_fraction,p.run_fraction,p.transom_fraction})
        if(!std::isfinite(v))throw std::invalid_argument("船型参数必须是有限数字");
    if(p.length_m<=0||p.beam_m<=0||p.design_draught_m<=0||p.depth_m<=p.design_draught_m)
        throw std::invalid_argument("主尺度必须为正数，型深必须大于设计吃水");
    if(p.midship_coefficient<0.5||p.midship_coefficient>=1||p.block_coefficient<=0||p.block_coefficient>=p.midship_coefficient)
        throw std::invalid_argument("要求 0 < Cb < Cm，且 0.5 ≤ Cm < 1");
    if(p.entrance_fraction<0.05||p.run_fraction<0.05||p.entrance_fraction+p.run_fraction>1||p.transom_fraction<0||p.transom_fraction>=1)
        throw std::invalid_argument("艏艉段比例各至少 0.05、合计不超过 1；艉板宽度比例须在 [0,1) 内");
    // Grid includes the two parallel-body joins and the design waterline exactly.
    auto build=[&](double exponent,double sectionExponent) {
        Hull hull;
        for(int i=0;i<=80;++i) {
            double u;
            if(i<=30)u=p.entrance_fraction*i/30;
            else if(i<=50)u=p.entrance_fraction+(1-p.entrance_fraction-p.run_fraction)*(i-30)/20;
            else u=1-p.run_fraction+p.run_fraction*(i-50)/30;
            if(!hull.stations.empty()&&u*p.length_m<=hull.stations.back().x_m)continue;
            double width=1;
            if(u<p.entrance_fraction)width=std::pow(std::sin(std::numbers::pi/2*u/p.entrance_fraction),exponent);
            else if(u>1-p.run_fraction)width=p.transom_fraction+(1-p.transom_fraction)*std::pow(std::sin(std::numbers::pi/2*(1-u)/p.run_fraction),exponent);
            Station s{u*p.length_m,{}};
            for(int j=0;j<=40;++j) {
                // Squared spacing resolves the rounded bilge near the keel.
                double z=p.design_draught_m*std::pow(j/40.0,2);
                s.offsets.push_back({z,p.beam_m/2*width*std::pow(z/p.design_draught_m,sectionExponent)});
            }
            for(int j=1;j<=10;++j)s.offsets.push_back({p.design_draught_m+(p.depth_m-p.design_draught_m)*j/10,p.beam_m/2*width});
            hull.stations.push_back(s);
        }
        return hull;
    };
    // Match Cm on the actual piecewise-linear vertical grid, rather than assuming
    // the continuous power-law section's integral survives discretization.
    auto sectionCm=[](double exponent) {
        double sum=0;
        for(int j=1;j<=40;++j) {
            double a=std::pow((j-1)/40.0,2),b=std::pow(j/40.0,2);
            sum+=(b-a)*(std::pow(a,exponent)+std::pow(b,exponent))/2;
        }
        return sum;
    };
    double lo=0.00001,hi=4;
    if(sectionCm(lo)<p.midship_coefficient)throw std::invalid_argument("当前网格无法达到指定中横剖面系数");
    for(int i=0;i<60;++i){double mid=(lo+hi)/2;if(sectionCm(mid)>p.midship_coefficient)lo=mid;else hi=mid;}
    const double exponent=(lo+hi)/2;
    auto cb=[&](double q){return hydrostatics(build(q,exponent),p.design_draught_m).volume_m3/(p.length_m*p.beam_m*p.design_draught_m);};
    lo=0.05;hi=20;
    if(p.block_coefficient>cb(lo)||p.block_coefficient<cb(hi))throw std::invalid_argument("指定 Cb 与艏艉段比例、艉板宽度不相容；请调整船型参数");
    for(int i=0;i<50;++i){double mid=(lo+hi)/2;if(cb(mid)>p.block_coefficient)lo=mid;else hi=mid;}
    return build((lo+hi)/2,exponent);
}
}

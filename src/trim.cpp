#include "naval/core.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace naval {
namespace {
struct Slice {double area=0,mz=0,width=0;};
Slice slice(const Station& s,double t) {
    Slice r;
    for(std::size_t j=1;j<s.offsets.size();++j) {
        auto a=s.offsets[j-1],b=s.offsets[j];if(t<=a.z_m)break;
        double dz=std::min(t,b.z_m)-a.z_m,k=(b.half_breadth_m-a.half_breadth_m)/(b.z_m-a.z_m);
        r.area+=2*a.half_breadth_m*dz+k*dz*dz;
        r.mz+=2*(a.z_m*a.half_breadth_m*dz+(a.z_m*k+a.half_breadth_m)*dz*dz/2+k*dz*dz*dz/3);
        r.width=2*(a.half_breadth_m+k*dz);
    }
    return r;
}
struct Integral {double v=0,mx=0,mz=0,vd=0,vs=0,mxd=0,mxs=0,mzd=0,mzs=0;};
Integral integrate(const Hull& hull,double d,double slope,double cutoff=INFINITY) {
    Integral r;
    const double origin=(hull.stations.front().x_m+hull.stations.back().x_m)/2;
    constexpr std::array<double,4> nodes{-0.8611363115940526,-0.3399810435848563,0.3399810435848563,0.8611363115940526};
    constexpr std::array<double,4> weights{0.3478548451374538,0.6521451548625461,0.6521451548625461,0.3478548451374538};
    for(std::size_t i=1;i<hull.stations.size();++i) {
        const auto& a=hull.stations[i-1];const auto& b=hull.stations[i];double dx=b.x_m-a.x_m;
        if(cutoff<=a.x_m)break;
        double end=std::min(1.0,(cutoff-a.x_m)/dx);
        double ta=d+slope*(a.x_m-origin),tb=d+slope*(b.x_m-origin);
        std::vector<double> cuts{0,end};
        if(ta!=tb)for(auto p:a.offsets) {double f=(p.z_m-ta)/(tb-ta);if(f>0&&f<end)cuts.push_back(f);}
        std::sort(cuts.begin(),cuts.end());
        // Split where the tilted waterline crosses each vertical grid level.
        // Four-point Gauss integrates the resulting polynomial moments exactly.
        for(std::size_t j=1;j<cuts.size();++j)for(int k=0;k<4;++k) {
            double half=(cuts[j]-cuts[j-1])/2,mid=(cuts[j]+cuts[j-1])/2;
            double f=mid+half*nodes[k],w=dx*half*weights[k];
            double x=a.x_m-origin+dx*f,t=d+slope*x;
            auto sa=slice(a,t),sb=slice(b,t);
            double ar=std::lerp(sa.area,sb.area,f),mz=std::lerp(sa.mz,sb.mz,f),br=std::lerp(sa.width,sb.width,f);
            r.v+=w*ar;r.mx+=w*x*ar;r.mz+=w*mz;
            r.vd+=w*br;r.vs+=w*br*x;
            r.mxd+=w*br*x;r.mxs+=w*br*x*x;
            r.mzd+=w*br*t;r.mzs+=w*br*t*x;
        }
    }
    return r;
}
}
TrimResult solve_trim(const Hull& hull,double mass,double rho,double lcg,double kg,double initial) {
    // Public entry point validates the grid and the initial immersion as well.
    hydrostatics(hull,initial);
    for(double v:{mass,rho,lcg,kg,initial})if(!std::isfinite(v))throw std::invalid_argument("纵倾求解参数必须有限");
    if(mass<=0||rho<=0)throw std::invalid_argument("纵倾求解的质量与密度必须为正数");
    double length=hull.stations.back().x_m-hull.stations.front().x_m;
    double origin=(hull.stations.back().x_m+hull.stations.front().x_m)/2;
    double depth=hull.stations.front().offsets.back().z_m,target=mass/rho,gx=lcg-origin;
    auto admissible=[&](double d,double s){double span=std::abs(s)*length/2;return std::isfinite(d)&&std::isfinite(s)&&d-span>0&&d+span<depth&&std::abs(s)<=std::tan(10*std::numbers::pi/180);};
    auto moment=[&](const Integral& h,double s){return h.mx-gx*h.v+s*(h.mz-kg*h.v);};
    auto residual=[&](const Integral& h,double s){return std::max(std::abs(h.v-target)/target,std::abs(moment(h,s))/(target*length));};
    double d=initial,s=0;
    for(int iteration=0;iteration<40;++iteration) {
        auto h=integrate(hull,d,s);
        double f=h.v-target,g=moment(h,s);
        double gd=h.mxd-gx*h.vd+s*(h.mzd-kg*h.vd);
        double gs=h.mxs-gx*h.vs+h.mz-kg*h.v+s*(h.mzs-kg*h.vs);
        if(admissible(d,s)&&std::abs(f)<=target*1e-11&&std::abs(g)<=target*length*1e-11) {
            TrimResult r;r.mid_draught_m=d;r.forward_draught_m=d-s*length/2;r.aft_draught_m=d+s*length/2;
            r.slope=s;r.angle_deg=std::atan(s)*180/std::numbers::pi;r.volume_m3=h.v;r.lcb_m=origin+h.mx/h.v;r.kb_m=h.mz/h.v;
            r.mass_residual_kg=f*rho;r.moment_residual_nm=g*rho*9.80665/std::sqrt(1+s*s);
            r.longitudinally_stable=h.vd>0&&gs-gd*h.vs/h.vd>0;r.iterations=iteration;
            return r;
        }
        double det=h.vd*gs-h.vs*gd;
        if(!std::isfinite(det)||std::abs(det)<1e-14)break;
        double dd=(-f*gs+h.vs*g)/det,ds=(-h.vd*g+gd*f)/det;
        bool accepted=false;
        for(int j=0;j<24;++j) {
            double factor=std::ldexp(1.0,-j),nd=d+factor*dd,ns=s+factor*ds;
            if(!admissible(nd,ns))continue;
            if(residual(integrate(hull,nd,ns),ns)<residual(h,s)) {d=nd;s=ns;accepted=true;break;}
        }
        if(!accepted)break;
    }
    throw std::invalid_argument("纵倾求解未收敛：要求首尾吃水在船体网格内且纵倾不超过 10°；未输出自由浮态");
}
std::vector<BuoyancyPrefix> buoyancy_prefixes(const Hull& hull,const TrimResult& trim,const std::vector<double>& locations) {
    hydrostatics(hull,trim.mid_draught_m);
    double span=std::abs(trim.slope)*(hull.stations.back().x_m-hull.stations.front().x_m)/2;
    if(!std::isfinite(trim.slope)||trim.mid_draught_m-span<=0||trim.mid_draught_m+span>=hull.stations.front().offsets.back().z_m)
        throw std::invalid_argument("浮力分布需要有效的纵倾浮态");
    std::vector<BuoyancyPrefix> result;
    for(double x:locations) {
        if(!std::isfinite(x))throw std::invalid_argument("载荷积分位置必须有限");
        auto h=integrate(hull,trim.mid_draught_m,trim.slope,x);result.push_back({h.v,h.mx,h.mz});
    }
    return result;
}
}

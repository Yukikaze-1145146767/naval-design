#include "naval/stability.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace naval {
namespace {
struct Point {double y,z;};
struct Slice {double weight;std::vector<Point> polygon;};
struct Geometry {std::vector<Slice> slices;double full_volume=0,depth=0,top_half_width=0;};
struct Integral {double volume=0,my=0,mz=0;};
Geometry prepare(const Design& d) {
    validate(d);Geometry g;
    g.depth=d.hull.stations.front().offsets.back().z_m;
    g.full_volume=hydrostatics(d.hull,g.depth).volume_m3;
    for(const auto& s:d.hull.stations)g.top_half_width=std::max(g.top_half_width,s.offsets.back().half_breadth_m);
    constexpr std::array<double,4> nodes{-0.8611363115940526,-0.3399810435848563,0.3399810435848563,0.8611363115940526};
    constexpr std::array<double,4> weights{0.3478548451374538,0.6521451548625461,0.6521451548625461,0.3478548451374538};
    for(std::size_t i=1;i<d.hull.stations.size();++i) {
        const auto& a=d.hull.stations[i-1];const auto& b=d.hull.stations[i];
        for(int k=0;k<4;++k) {
            double f=(nodes[k]+1)/2;Slice slice{(b.x_m-a.x_m)*weights[k]/2,{}};
            for(std::size_t j=0;j<a.offsets.size();++j)slice.polygon.push_back({std::lerp(a.offsets[j].half_breadth_m,b.offsets[j].half_breadth_m,f),a.offsets[j].z_m});
            for(std::size_t j=a.offsets.size();j>0;--j)slice.polygon.push_back({-std::lerp(a.offsets[j-1].half_breadth_m,b.offsets[j-1].half_breadth_m,f),a.offsets[j-1].z_m});
            g.slices.push_back(std::move(slice));
        }
    }
    return g;
}
Integral integrate(const Geometry& geometry,double ny,double nz,double offset) {
    Integral r;std::vector<Point> clipped;
    for(const auto& slice:geometry.slices) {
        clipped.clear();const auto& polygon=slice.polygon;
        for(std::size_t i=0;i<polygon.size();++i) {
            Point a=polygon[i],b=polygon[(i+1)%polygon.size()];
            double da=ny*a.y+nz*a.z-offset,db=ny*b.y+nz*b.z-offset;
            if(da<=0)clipped.push_back(a);
            if((da<=0)!=(db<=0)) {double t=da/(da-db);clipped.push_back({std::lerp(a.y,b.y,t),std::lerp(a.z,b.z,t)});}
        }
        double area=0,my=0,mz=0;
        for(std::size_t i=0;i<clipped.size();++i) {
            auto a=clipped[i],b=clipped[(i+1)%clipped.size()];double cross=a.y*b.z-b.y*a.z;
            area+=cross/2;my+=(a.y+b.y)*cross/6;mz+=(a.z+b.z)*cross/6;
        }
        r.volume+=slice.weight*area;r.my+=slice.weight*my;r.mz+=slice.weight*mz;
    }
    return r;
}
HeelPoint solve(const Design& design,const Geometry& geometry,double angle) {
    if(!std::isfinite(angle)||std::abs(angle)>90)throw std::invalid_argument("横倾角必须在 -90° 到 90° 之间");
    double mass=0,my=0,mz=0;
    for(const auto& w:effective_weights(design)){mass+=w.mass_kg;my+=w.mass_kg*w.y_m;mz+=w.mass_kg*w.z_m;}
    double target=mass/design.water_density_kg_m3;
    if(!std::isfinite(target)||target<=0||target>=geometry.full_volume)throw std::invalid_argument("密闭船体的排水体积不足，不能计算 GZ 曲线");
    double phi=angle*std::numbers::pi/180,ny=-std::sin(phi),nz=std::cos(phi);
    double lo=INFINITY,hi=-INFINITY;
    for(const auto& s:geometry.slices)for(auto p:s.polygon){double v=ny*p.y+nz*p.z;lo=std::min(lo,v);hi=std::max(hi,v);}
    for(int i=0;i<48;++i) {double m=(lo+hi)/2;if(integrate(geometry,ny,nz,m).volume<target)lo=m;else hi=m;}
    auto h=integrate(geometry,ny,nz,(lo+hi)/2);
    HeelPoint r;r.angle_deg=angle;r.waterplane_offset_m=(lo+hi)/2;r.volume_m3=h.volume;r.tcb_m=h.my/h.volume;r.kb_m=h.mz/h.volume;
    r.gz_m=(r.tcb_m-my/mass)*std::cos(phi)+(r.kb_m-mz/mass)*std::sin(phi);
    r.mass_residual_kg=h.volume*design.water_density_kg_m3-mass;
    r.deck_edge_immersed=nz*geometry.depth-std::abs(ny)*geometry.top_half_width-r.waterplane_offset_m<=1e-8;
    r.opening_clearance_m=INFINITY;
    for(const auto& o:design.openings) {
        double clearance=ny*o.y_m+nz*o.z_m-r.waterplane_offset_m;
        r.opening_clearance_m=std::min(r.opening_clearance_m,clearance);
        if(clearance<=0)r.immersed_openings.push_back(o.name);
    }
    if(!std::isfinite(r.gz_m)||std::abs(r.mass_residual_kg)>std::max(1e-5,mass*1e-10))throw std::invalid_argument("横倾质量平衡未满足容差");
    return r;
}
}
HeelPoint heel_point(const Design& d,double angle) {return solve(d,prepare(d),angle);}
std::vector<HeelPoint> stability_curve(const Design& d) {
    auto geometry=prepare(d);std::vector<HeelPoint> curve;
    for(int angle=0;angle<=90;angle+=5)curve.push_back(solve(d,geometry,angle));
    return curve;
}
StabilityAnalysis analyze_stability(const Design& d) {
    auto geometry=prepare(d);StabilityAnalysis result;
    for(int angle=0;angle<=90;angle+=5)result.points.push_back(solve(d,geometry,angle));
    if(d.openings.empty())return result;
    for(std::size_t i=0;i<result.points.size();++i) {
        if(result.points[i].opening_clearance_m>0)continue;
        double lo=i?result.points[i-1].angle_deg:0,hi=result.points[i].angle_deg;
        result.bracket_start_deg=lo;result.bracket_end_deg=hi;
        while(hi-lo>1e-7) {
            double mid=(lo+hi)/2;
            if(solve(d,geometry,mid).opening_clearance_m>0)lo=mid;else hi=mid;
        }
        result.downflooding_angle_deg=hi;break;
    }
    return result;
}
}

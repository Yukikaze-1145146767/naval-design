#include "naval/core.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace naval {
namespace {
constexpr double gravity = 9.80665;
void require(bool condition, const std::string& message) {
    if (!condition) throw std::invalid_argument(message);
}
bool finite(double x) { return std::isfinite(x); }
void validate_hull(const Hull& hull) {
    require(hull.stations.size() >= 2, "Hull needs at least two stations.");
    double previous_x = -INFINITY;
    const auto& grid = hull.stations.front().offsets;
    require(grid.size() >= 2, "Each station needs at least two offsets.");
    require(grid.front().z_m == 0, "The common keel datum must be z = 0.");
    for (const auto& s : hull.stations) {
        require(finite(s.x_m) && s.x_m > previous_x, "Station x coordinates must be finite and increasing.");
        previous_x = s.x_m;
        require(s.offsets.size() == grid.size(), "Stations must share one vertical grid.");
        double previous_z = -INFINITY;
        for (std::size_t j = 0; j < s.offsets.size(); ++j) {
            const auto& p = s.offsets[j];
            require(finite(p.z_m) && p.z_m > previous_z && p.z_m == grid[j].z_m,
                    "Offset heights must be finite, increasing and common to all stations.");
            require(finite(p.half_breadth_m) && p.half_breadth_m >= 0,
                    "Half breadth must be finite and nonnegative.");
            previous_z = p.z_m;
        }
    }
}
struct Section { double area=0, vertical_moment=0, breadth=0; };
Section section(const Station& s, double t) {
    Section r;
    for (std::size_t j=1; j<s.offsets.size(); ++j) {
        const auto a=s.offsets[j-1], b=s.offsets[j];
        if (t <= a.z_m) break;
        double h=std::min(t,b.z_m)-a.z_m;
        double slope=(b.half_breadth_m-a.half_breadth_m)/(b.z_m-a.z_m);
        double end=a.half_breadth_m+slope*h;
        r.area += h*(a.half_breadth_m+end);
        r.vertical_moment += 2*(a.z_m*a.half_breadth_m*h
            +(a.z_m*slope+a.half_breadth_m)*h*h/2+slope*h*h*h/3);
        r.breadth=2*end;
    }
    return r;
}
struct Vec { double x,y,z; };
Vec operator-(Vec a, Vec b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec cross(Vec a, Vec b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
double norm(Vec a) { return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z); }
double submerged_triangle(Vec a, Vec b, Vec c, double t) {
    std::vector<Vec> input{a,b,c}, clipped;
    for (std::size_t i=0; i<input.size(); ++i) {
        Vec p=input[i], q=input[(i+1)%input.size()];
        bool pin=p.z<=t, qin=q.z<=t;
        if(pin) clipped.push_back(p);
        if(pin!=qin) {
            double f=(t-p.z)/(q.z-p.z);
            clipped.push_back({p.x+f*(q.x-p.x),p.y+f*(q.y-p.y),t});
        }
    }
    double area=0;
    for(std::size_t i=1;i+1<clipped.size();++i)
        area+=norm(cross(clipped[i]-clipped[0],clipped[i+1]-clipped[0]))/2;
    return area;
}
double wetted(const Hull& hull, double t) {
    double area=0;
    for(std::size_t i=1;i<hull.stations.size();++i) {
        const auto& a=hull.stations[i-1]; const auto& b=hull.stations[i];
        for(std::size_t j=1;j<a.offsets.size();++j) {
            Vec p{a.x_m,a.offsets[j-1].half_breadth_m,a.offsets[j-1].z_m};
            Vec q{b.x_m,b.offsets[j-1].half_breadth_m,b.offsets[j-1].z_m};
            Vec r{b.x_m,b.offsets[j].half_breadth_m,b.offsets[j].z_m};
            Vec s{a.x_m,a.offsets[j].half_breadth_m,a.offsets[j].z_m};
            area+=2*(submerged_triangle(p,q,r,t)+submerged_triangle(p,r,s,t));
        }
        // 非零龙骨半宽对应平底；首尾非零剖面按平面封闭。
        area+=(b.x_m-a.x_m)*(a.offsets.front().half_breadth_m+b.offsets.front().half_breadth_m);
    }
    return area+section(hull.stations.front(),t).area+section(hull.stations.back(),t).area;
}
Hydrostatics integrate(const Hull& hull, double t, bool surface) {
    Hydrostatics r; double mx=0,mz=0,wx=0,wxx=0;
    for(std::size_t i=1;i<hull.stations.size();++i) {
        const auto& a=hull.stations[i-1]; const auto& b=hull.stations[i];
        auto sa=section(a,t), sb=section(b,t);
        double dx=b.x_m-a.x_m;
        for(int j=0;j<3;++j) {
            double f=j*0.5, x=a.x_m+dx*f, w=dx*(j==1?4.0:1.0)/6;
            double ar=std::lerp(sa.area,sb.area,f), br=std::lerp(sa.breadth,sb.breadth,f);
            r.volume_m3+=w*ar; mx+=w*ar*x;
            mz+=w*std::lerp(sa.vertical_moment,sb.vertical_moment,f);
            r.waterplane_area_m2+=w*br; wx+=w*br*x; wxx+=w*br*x*x;
            r.transverse_second_moment_m4+=w*br*br*br/12;
        }
    }
    if(r.volume_m3>0) { r.lcb_m=mx/r.volume_m3; r.kb_m=mz/r.volume_m3; }
    if(r.waterplane_area_m2>0) {
        r.lcf_m=wx/r.waterplane_area_m2;
        r.longitudinal_second_moment_m4=std::max(0.0,wxx-wx*r.lcf_m);
    }
    if(surface && t>0) r.wetted_area_m2=wetted(hull,t);
    for(double value:{r.volume_m3,r.lcb_m,r.kb_m,r.waterplane_area_m2,r.lcf_m,
        r.transverse_second_moment_m4,r.longitudinal_second_moment_m4,r.wetted_area_m2})
        require(finite(value),"Hull integration overflowed; check dimensions and coordinate datum.");
    return r;
}
}
void validate(const Design& d) {
    validate_hull(d.hull);
    require(!d.name.empty(),"Design needs a name.");
    require(d.year>=1890 && d.year<=1950,"Design year must be between 1890 and 1950.");
    require(finite(d.water_density_kg_m3)&&d.water_density_kg_m3>0,"Water density must be positive.");
    require(finite(d.kinematic_viscosity_m2_s)&&d.kinematic_viscosity_m2_s>0,"Viscosity must be positive.");
    require(finite(d.speed_knots)&&d.speed_knots>=0,"Speed must be nonnegative.");
    require(!d.weights.empty(),"At least one weight item is required.");
    for(const auto& w:d.weights) {
        require(!w.name.empty(),"Weight item needs a name.");
        require(finite(w.mass_kg)&&w.mass_kg>0,"Every weight must be positive and finite.");
        require(finite(w.x_m)&&finite(w.y_m)&&finite(w.z_m),"Weight positions must be finite.");
        require(finite(w.length_m)&&w.length_m>=0&&finite(w.x_m-w.length_m/2)&&finite(w.x_m+w.length_m/2),"重量分布长度必须非负且有限");
    }
    for(const auto& t:d.tanks) {
        require(finite(t.liquid_density_kg_m3)&&t.liquid_density_kg_m3>0,"Tank density must be positive.");
        require(finite(t.transverse_second_moment_m4)&&t.transverse_second_moment_m4>=0,"Tank free surface moment must be nonnegative.");
    }
    if(d.propulsion.enabled)validate_propulsion(d.propulsion);
    for(const auto& a:d.armament) {
        auto blank=[](const std::string& text){return text.find_first_not_of(" \t\r\n")==std::string::npos;};
        require(!blank(a.name)&&!blank(a.source_note),"武备必须填写名称及参数来源说明");
        require(a.mount_count>=1&&a.mount_count<=1000&&a.barrels_per_mount>=1&&a.barrels_per_mount<=16&&a.rounds_per_barrel>=0&&a.rounds_per_barrel<=100000,"炮座数、每座炮管数与每管备弹量超出范围");
        require(finite(a.caliber_mm)&&a.caliber_mm>0&&finite(a.mount_mass_kg)&&a.mount_mass_kg>0&&finite(a.round_mass_kg)&&a.round_mass_kg>=0&&(a.rounds_per_barrel==0||a.round_mass_kg>0),"口径与整座重量须为正数，有备弹时每发完整弹药重量须为正数");
        for(double v:{a.x_m,a.y_m,a.z_m,a.magazine_x_m,a.magazine_y_m,a.magazine_z_m,a.length_m,a.magazine_length_m})require(finite(v),"武备和弹药坐标及分布长度必须有限");
        require(a.length_m>=0&&a.magazine_length_m>=0,"武备与弹药分布长度不能为负数");
        require(finite(a.x_m-a.length_m/2)&&finite(a.x_m+a.length_m/2)
            &&finite(a.magazine_x_m-a.magazine_length_m/2)&&finite(a.magazine_x_m+a.magazine_length_m/2),
            "武备与弹药分布端点必须有限");
        require(finite(a.mount_mass_kg*a.mount_count)&&finite(a.round_mass_kg*a.mount_count*a.barrels_per_mount*a.rounds_per_barrel),"武备重量计算溢出");
    }
    for(const auto& o:d.openings) {
        require(!o.name.empty()&&finite(o.x_m)&&finite(o.y_m)&&finite(o.z_m),"进水开口必须有名称及有限坐标");
        require(o.x_m>=d.hull.stations.front().x_m&&o.x_m<=d.hull.stations.back().x_m&&o.z_m>=0,"开口纵向位置必须在船长范围内，高度不能低于龙骨");
    }
    for(const auto& a:d.armour) {
        require(!a.name.empty()&&finite(a.area_m2)&&a.area_m2>0&&finite(a.thickness_mm)&&a.thickness_mm>0&&finite(a.density_kg_m3)&&a.density_kg_m3>0,"装甲面积、厚度与密度必须为正数，并填写名称");
        require(finite(a.x_m)&&finite(a.y_m)&&finite(a.z_m),"装甲重心坐标不合法");
    }
}
std::vector<Weight> effective_weights(const Design& d) {
    auto weights=d.weights;
    if(d.propulsion.enabled) {
        const auto& p=d.propulsion;
        weights.push_back({"动力装置",p.installed_shaft_kw*p.machinery_kg_per_kw,p.machinery_x_m,0,p.machinery_z_m});
        if(p.fuel_kg>0)weights.push_back({"燃料",p.fuel_kg,p.fuel_x_m,0,p.fuel_z_m});
    }
    for(const auto& a:d.armour)weights.push_back({a.name,a.area_m2*a.thickness_mm*0.001*a.density_kg_m3,a.x_m,a.y_m,a.z_m});
    for(const auto& a:d.armament) {
        weights.push_back({a.name+" / 炮座",a.mount_mass_kg*a.mount_count,a.x_m,a.y_m,a.z_m,a.length_m});
        if(a.rounds_per_barrel>0)weights.push_back({a.name+" / 弹药",a.round_mass_kg*a.mount_count*a.barrels_per_mount*a.rounds_per_barrel,a.magazine_x_m,a.magazine_y_m,a.magazine_z_m,a.magazine_length_m});
    }
    return weights;
}
Hydrostatics hydrostatics(const Hull& hull,double t) {
    validate_hull(hull);
    require(finite(t)&&t>=0&&t<=hull.stations.front().offsets.back().z_m,"Draught is outside the hull vertical grid.");
    return integrate(hull,t,true);
}
Result evaluate(const Design& d) {
    validate(d); Result r;
    for(const auto& w:effective_weights(d)) {
        r.mass_kg+=w.mass_kg; r.lcg_m+=w.mass_kg*w.x_m;
        r.tcg_m+=w.mass_kg*w.y_m; r.kg_m+=w.mass_kg*w.z_m;
    }
    require(finite(r.mass_kg)&&finite(r.lcg_m)&&finite(r.tcg_m)&&finite(r.kg_m),"Weight totals overflowed.");
    r.lcg_m/=r.mass_kg; r.tcg_m/=r.mass_kg; r.kg_m/=r.mass_kg;
    double lo=0,hi=d.hull.stations.front().offsets.back().z_m;
    require(integrate(d.hull,hi,false).volume_m3*d.water_density_kg_m3>r.mass_kg,
            "Weight exceeds buoyancy below the top of the hull; no positive freeboard solution.");
    for(int i=0;i<80;++i) {
        double mid=(lo+hi)/2;
        if(integrate(d.hull,mid,false).volume_m3*d.water_density_kg_m3<r.mass_kg) lo=mid; else hi=mid;
    }
    r.draught_m=(lo+hi)/2; r.hydro=integrate(d.hull,r.draught_m,true);
    for(const auto& t:d.tanks) r.free_surface_correction_m+=t.liquid_density_kg_m3*t.transverse_second_moment_m4/r.mass_kg;
    r.gm_transverse_m=r.hydro.kb_m+r.hydro.transverse_second_moment_m4/r.hydro.volume_m3-r.kg_m-r.free_surface_correction_m;
    r.gm_longitudinal_m=r.hydro.kb_m+r.hydro.longitudinal_second_moment_m4/r.hydro.volume_m3-r.kg_m;
    r.trim_moment_nm=r.mass_kg*gravity*(r.lcg_m-r.hydro.lcb_m);
    r.mass_residual_kg=r.hydro.volume_m3*d.water_density_kg_m3-r.mass_kg;
    require(std::abs(r.mass_residual_kg)<=std::max(1e-6,r.mass_kg*1e-10),
            "Draught solve did not meet the mass-balance tolerance.");
    double length=d.hull.stations.back().x_m-d.hull.stations.front().x_m;
    double speed=d.speed_knots*1852/3600;
    r.reynolds_number=speed*length/d.kinematic_viscosity_m2_s;
    r.froude_number=speed/std::sqrt(gravity*length);
    if(speed>0 && r.reynolds_number>=5e5) {
        double cf=0.075/std::pow(std::log10(r.reynolds_number)-2,2);
        r.friction_resistance_n=0.5*d.water_density_kg_m3*speed*speed*r.hydro.wetted_area_m2*cf;
        r.friction_effective_power_w=r.friction_resistance_n*speed;
    } else if(speed>0) {
        throw std::invalid_argument("ITTC friction requires Re >= 500000 in this implementation.");
    }
    for(double value:{r.gm_transverse_m,r.gm_longitudinal_m,r.free_surface_correction_m,
        r.trim_moment_nm,r.mass_residual_kg,r.reynolds_number,r.froude_number,
        r.friction_resistance_n,r.friction_effective_power_w})
        require(finite(value),"Calculation overflowed; check input magnitudes.");
    try {
        r.trim=solve_trim(d.hull,r.mass_kg,d.water_density_kg_m3,r.lcg_m,r.kg_m,r.draught_m);
        r.trim_status="纵向质量与力矩平衡已收敛（横倾固定为零）";
        if(!r.trim->longitudinally_stable)r.warnings.push_back("求得的纵倾平衡点缺乏正的纵向回复刚度。");
    } catch(const std::invalid_argument& e) {r.trim_status=e.what();r.warnings.push_back(r.trim_status);}
    r.warnings.push_back("GM、湿面积和阻力仍按平浮参考状态计算；自由纵倾结果单独列出，横倾平衡尚未求解。");
    if(d.propulsion.enabled) {
        r.machinery_mass_kg=d.propulsion.installed_shaft_kw*d.propulsion.machinery_kg_per_kw;
        r.fuel_mass_kg=d.propulsion.fuel_kg;
    }
    for(const auto& a:d.armour)r.armour_mass_kg+=a.area_m2*a.thickness_mm*0.001*a.density_kg_m3;
    for(const auto& a:d.armament) {
        r.armament_mass_kg+=a.mount_mass_kg*a.mount_count;
        r.ammunition_mass_kg+=a.round_mass_kg*a.mount_count*a.barrels_per_mount*a.rounds_per_barrel;
        r.gun_barrels+=a.mount_count*a.barrels_per_mount;
    }
    if(!d.armament.empty())r.warnings.push_back("武备采用输入的整座重量与每发完整弹药重量，不按口径自动估重；不要在重量清单中重复计入。炮座重量若已含装甲，不应再次添加同一装甲重量。");
    if(d.resistance.enabled) {
        double beam=0,am=0;
        for(const auto& station:d.hull.stations){auto s=section(station,r.draught_m);beam=std::max(beam,s.breadth);am=std::max(am,s.area);}
        ResistanceHull h{length,beam,r.draught_m,r.hydro.volume_m3,am/(beam*r.draught_m),
            r.hydro.waterplane_area_m2/(length*beam),100*((d.hull.stations.front().x_m+d.hull.stations.back().x_m)/2-r.hydro.lcb_m)/length,
            r.hydro.wetted_area_m2,section(d.hull.stations.back(),r.draught_m).area};
        try {
            r.resistance=holtrop_1982(h,d.resistance,d.speed_knots,d.water_density_kg_m3,d.kinematic_viscosity_m2_s);
            r.resistance_status="Holtrop–Mennen 1982";
            for(const auto& w:r.resistance->warnings)r.warnings.push_back(w);
            if(d.propulsion.enabled) {
                r.powering=powering(h,d.resistance,d.propulsion,d.speed_knots,d.water_density_kg_m3,d.kinematic_viscosity_m2_s);
                if(!r.powering->cruise_feasible)r.warnings.push_back("巡航工况超出安装功率或模型航速范围；没有输出有效续航预测。");
                if(r.powering->power_margin_kw<0)r.warnings.push_back("目标航速所需轴功率超过安装功率。");
                r.warnings.push_back("续航按当前满燃料排水量恒定估计；动力比重量、推进效率和负荷耗油率均为可编辑设计假设。");
            }
        } catch(const std::invalid_argument& e) {r.resistance_status=e.what();r.warnings.push_back("阻力或动力计算不可用："+r.resistance_status);}
    } else {
        r.resistance_status="仅 ITTC 摩擦分量";
        r.warnings.push_back("ITTC-1957 friction component only; this is NOT total resistance or shaft power.");
    }
    r.warnings.push_back("Wetted area uses clipped triangular panels; refine the hull grid to check convergence.");
    if(r.gm_transverse_m<=0) r.warnings.push_back("Nonpositive corrected transverse GM: upright initial stability is lost.");
    if(std::abs(r.lcg_m-r.hydro.lcb_m)>0.001) r.warnings.push_back("平浮参考状态存在纵向不平衡；请查看单独求解的首尾吃水。");
    if(std::abs(r.tcg_m)>0.001) r.warnings.push_back("Nonzero transverse center of gravity: upright condition is not in heel equilibrium.");
    if(!d.tanks.empty()) r.warnings.push_back("Tank correction is transverse and small-angle only; include liquid mass in weight items.");
    return r;
}
Hull make_wigley(double l,double b,double h,int n,int m) {
    require(finite(l)&&finite(b)&&finite(h)&&l>0&&b>0&&h>0,"Hull dimensions must be positive and finite.");
    require(n>=3&&n<=401&&m>=3&&m<=201,"Hull grid must be 3..401 stations and 3..201 levels.");
    Hull hull;
    for(int i=0;i<n;++i) {
        double x=l*i/(n-1), u=2*x/l-1; Station s{x,{}};
        for(int j=0;j<m;++j) {
            double z=h*j/(m-1), v=1-z/h;
            s.offsets.push_back({z,b/2*(1-u*u)*(1-v*v)});
        }
        hull.stations.push_back(s);
    }
    return hull;
}
Design example_design() {
    Design d; d.name="Wigley verification design"; d.hull=make_wigley(120,16,10);
    d.weights={{"船体与舾装（设计输入）",4500000,60,0,5.8,96}};
    d.resistance.enabled=true;d.propulsion.enabled=true;
    return d;
}
}

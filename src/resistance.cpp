#include "naval/resistance.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace naval {
namespace {
constexpr double g=9.80665, knot=1852.0/3600;
void check(bool condition,const char* message) { if(!condition)throw std::invalid_argument(message); }
void positive(double x,const char* message) {check(std::isfinite(x)&&x>0,message);}
void nonnegative(double x,const char* message) {check(std::isfinite(x)&&x>=0,message);}
void validate_hull(const ResistanceHull& h) {
    positive(h.length_m,"阻力模型：水线长必须为正数");positive(h.beam_m,"阻力模型：水线宽必须为正数");
    positive(h.draught_m,"阻力模型：吃水必须为正数");positive(h.volume_m3,"阻力模型：排水体积必须为正数");
    check(std::isfinite(h.midship_coefficient)&&h.midship_coefficient>0&&h.midship_coefficient<=1.000001,"阻力模型：中横剖面系数不合法");
    check(std::isfinite(h.waterplane_coefficient)&&h.waterplane_coefficient>0&&h.waterplane_coefficient<1,"Holtrop 模型要求水线面系数小于 1");
    check(std::isfinite(h.lcb_forward_percent),"阻力模型：浮心位置不合法");
    positive(h.wetted_area_m2,"阻力模型：湿表面积必须为正数");nonnegative(h.transom_area_m2,"阻力模型：浸水艉板面积不合法");
}
}
double holtrop_wetted_area(const ResistanceHull& h,double ab) {
    double cb=h.volume_m3/(h.length_m*h.beam_m*h.draught_m);
    return h.length_m*(2*h.draught_m+h.beam_m)*std::sqrt(h.midship_coefficient)*
        (0.453+0.4425*cb-0.2862*h.midship_coefficient-0.003467*h.beam_m/h.draught_m+0.3696*h.waterplane_coefficient)+2.38*ab/cb;
}
ResistanceResult holtrop_1982(const ResistanceHull& h,const ResistanceSettings& s,double knots,double rho,double nu) {
    validate_hull(h);nonnegative(knots,"航速必须非负");positive(rho,"海水密度必须为正数");positive(nu,"运动黏度必须为正数");
    check(std::isfinite(s.stern_coefficient)&&s.stern_coefficient>=-10&&s.stern_coefficient<=10,"艉型系数须在 -10 至 10 之间");
    nonnegative(s.appendage_area_m2,"附体面积不合法");positive(s.appendage_factor,"附体阻力因子必须为正数");
    nonnegative(s.bulb_area_m2,"球艏面积不合法");nonnegative(s.bulb_center_z_m,"球艏中心高度不合法");
    check(std::isfinite(s.roughness_m)&&s.roughness_m>=0.00015,"当前粗糙度修正适用范围为 0.15 mm 及以上");
    const double l=h.length_m,b=h.beam_m,t=h.draught_m,vol=h.volume_m3,cm=h.midship_coefficient,cwp=h.waterplane_coefficient,lcb=h.lcb_forward_percent;
    ResistanceResult r;
    const double cb=vol/(l*b*t),cp=cb/cm,v=knots*knot,fn=v/std::sqrt(g*l);
    r.block_coefficient=cb;r.prismatic_coefficient=cp;r.froude_number=fn;
    check(cp>0.25&&cp<0.95,"Holtrop 模型的棱形系数必须在 0.25 与 0.95 之间");
    double lr=l*(1-cp+0.06*cp*lcb/(4*cp-1));
    check(lr>0&&1-cp+0.0225*lcb>0&&1-cp-0.0225*lcb>0,"船型参数超出 Holtrop 公式的数学定义域");
    const double tl=t/l,bl=b/l;
    double c12=tl>0.05?std::pow(tl,0.2228446):(tl>0.02?48.2*std::pow(tl-0.02,2.078)+0.479948:0.479948);
    r.form_factor=(1+0.003*s.stern_coefficient)*(0.93+c12*std::pow(b/lr,0.92497)*std::pow(0.95-cp,-0.521448)*std::pow(1-cp+0.0225*lcb,0.6906));
    r.entrance_angle_deg=1+89*std::exp(-std::pow(l/b,0.80856)*std::pow(1-cwp,0.30484)*std::pow(1-cp-0.0225*lcb,0.6367)*std::pow(lr/b,0.34574)*std::pow(100*vol/(l*l*l),0.16302));
    if(l/b<3.5||l/b>9.5||cm<0.5||cp<0.4||cp>0.93||std::abs(lcb)>5||r.entrance_angle_deg>70||s.bulb_area_m2>0.2*b*t*cm)
        r.warnings.push_back("船型超出采用的 Holtrop 几何适用范围，结果为外推估计。");
    if(fn>0.4)r.warnings.push_back("Fn > 0.40：超出本版对 1982 兴波公式采用的保守航速范围。");
    if(!s.allow_extrapolation&&!r.warnings.empty())throw std::invalid_argument(r.warnings.front()+"可在模型设置中明确启用外推。");
    if(v==0)return r;
    const double re=v*l/nu;
    check(re>=5e5&&std::isfinite(re),"ITTC 摩擦项要求有限的 Re >= 500000");
    const double cf=0.075/std::pow(std::log10(re)-2,2),q=0.5*rho*v*v;
    r.friction_n=q*h.wetted_area_m2*cf;r.viscous_n=r.form_factor*r.friction_n;
    r.appendage_n=q*s.appendage_area_m2*s.appendage_factor*cf;
    double c7=bl<0.11?0.229577*std::cbrt(bl):(bl<=0.25?bl:0.5-0.0625/bl);
    double c1=2223105*std::pow(c7,3.78613)*std::pow(t/b,1.07961)*std::pow(90-r.entrance_angle_deg,-1.37565);
    double c3=0,c2=1;
    if(s.bulb_area_m2>0) {
        const double ab=s.bulb_area_m2,hb=s.bulb_center_z_m;
        check(t>1.5*hb&&t-hb-0.25*std::sqrt(ab)>0,"球艏参数超出浸没球艏公式适用条件");
        c3=0.56*std::pow(ab,1.5)/(b*t*(0.31*std::sqrt(ab)+t-hb));
        c2=std::exp(-1.89*std::sqrt(c3));
        double pb=0.56*std::sqrt(ab)/(t-1.5*hb);
        double fni=v/std::sqrt(g*(t-hb-0.25*std::sqrt(ab))+0.15*v*v);
        r.bulb_n=0.11*std::exp(-3/(pb*pb))*std::pow(fni,3)*std::pow(ab,1.5)*rho*g/(1+fni*fni);
    }
    double c5=1-0.8*h.transom_area_m2/(b*t*cm);
    check(c5>=0,"浸水艉板面积过大");
    double c16=cp<0.8?8.07981*cp-13.8673*cp*cp+6.984388*cp*cp*cp:1.73014-0.7067*cp;
    double m1=0.0140407*l/t-1.75254*std::cbrt(vol)/l-4.79323*b/l-c16;
    double slender=l/std::cbrt(vol);
    double c15=slender<8?-1.69385:(l*l*l/vol>1727?0:-1.69385+(slender-8)/2.36);
    double m2=c15*cp*cp*std::exp(-0.1/(fn*fn));
    double lambda=1.446*cp-(l/b<12?0.03*l/b:0.36);
    r.wave_n=c1*c2*c5*vol*rho*g*std::exp(m1*std::pow(fn,-0.9)+m2*std::cos(lambda/(fn*fn)));
    if(h.transom_area_m2>0) {
        double fnt=v/std::sqrt(2*g*h.transom_area_m2/(b*(1+cwp)));
        double c6=fnt<5?0.2*(1-0.2*fnt):0;
        r.transom_n=q*h.transom_area_m2*c6;
    }
    double c4=std::min(t/l,0.04);
    double ca=0.006*std::pow(l+100,-0.16)-0.00205+0.003*std::sqrt(l/7.5)*std::pow(cb,4)*c2*(0.04-c4);
    if(s.roughness_m>0.00015)ca+=(0.105*std::cbrt(s.roughness_m)-0.005579)/std::cbrt(l);
    r.correlation_n=q*h.wetted_area_m2*ca;
    r.total_n=r.viscous_n+r.appendage_n+r.wave_n+r.bulb_n+r.transom_n+r.correlation_n;
    r.effective_kw=r.total_n*v/1000;
    for(double value:{r.friction_n,r.viscous_n,r.appendage_n,r.wave_n,r.bulb_n,r.transom_n,r.correlation_n,r.total_n,r.effective_kw})
        check(std::isfinite(value),"阻力计算溢出，请检查输入尺度");
    check(r.total_n>=0,"阻力回归产生负总阻力，无法使用此模型");
    return r;
}
void validate_propulsion(const Propulsion& p) {
    check(p.type=="reciprocating"||p.type=="direct_turbine"||p.type=="geared_turbine"||p.type=="diesel","未知动力类型");
    positive(p.installed_shaft_kw,"安装轴功率必须为正数");
    check(std::isfinite(p.propulsive_efficiency)&&p.propulsive_efficiency>0&&p.propulsive_efficiency<=1,"总推进效率须在 0 与 1 之间");
    check(std::isfinite(p.transmission_efficiency)&&p.transmission_efficiency>0&&p.transmission_efficiency<=1,"传动效率须在 0 与 1 之间");
    nonnegative(p.sea_margin,"海况功率余量不能为负数");positive(p.machinery_kg_per_kw,"动力装置比重量必须为正数");
    nonnegative(p.fuel_kg,"燃料重量不能为负数");
    check(std::isfinite(p.machinery_x_m)&&std::isfinite(p.machinery_z_m)&&std::isfinite(p.fuel_x_m)&&std::isfinite(p.fuel_z_m),"动力与燃料重心坐标不合法");
    check(std::isfinite(p.reserve_fraction)&&p.reserve_fraction>=0&&p.reserve_fraction<1,"燃料储备比例须在 0 至 1 之间");
    nonnegative(p.auxiliary_kw,"辅机功率不能为负数");positive(p.auxiliary_sfc_kg_kwh,"辅机耗油率必须为正数");positive(p.cruise_knots,"巡航航速必须为正数");
    check(p.fuel_curve.size()>=2&&p.fuel_curve.front().load_fraction==0&&p.fuel_curve.back().load_fraction==1,"耗油率曲线必须覆盖 0 到 1 的负荷比例");
    double previous=-1;
    for(const auto& pt:p.fuel_curve) {
        check(std::isfinite(pt.load_fraction)&&pt.load_fraction>previous&&pt.load_fraction<=1,"耗油率曲线负荷必须严格递增");
        positive(pt.kg_per_kwh,"耗油率必须为正数");previous=pt.load_fraction;
    }
}
double fuel_rate(const Propulsion& p,double shaft_kw) {
    validate_propulsion(p);nonnegative(shaft_kw,"轴功率不能为负数");
    check(shaft_kw<=p.installed_shaft_kw*(1+1e-10),"所需轴功率超过安装功率");
    double load=std::min(shaft_kw/p.installed_shaft_kw,1.0),sfc=p.fuel_curve.back().kg_per_kwh;
    for(std::size_t i=1;i<p.fuel_curve.size();++i)if(load<=p.fuel_curve[i].load_fraction) {
        auto a=p.fuel_curve[i-1],b=p.fuel_curve[i];
        sfc=std::lerp(a.kg_per_kwh,b.kg_per_kwh,(load-a.load_fraction)/(b.load_fraction-a.load_fraction));break;
    }
    return shaft_kw/p.transmission_efficiency*sfc+p.auxiliary_kw*p.auxiliary_sfc_kg_kwh;
}
PoweringResult powering(const ResistanceHull& hull,const ResistanceSettings& resistance,const Propulsion& p,double speed,double rho,double nu) {
    validate_propulsion(p);PoweringResult result;
    auto shaft=[&](double k){return holtrop_1982(hull,resistance,k,rho,nu).effective_kw*(1+p.sea_margin)/p.propulsive_efficiency;};
    result.required_shaft_kw=shaft(speed);result.brake_kw=result.required_shaft_kw/p.transmission_efficiency;
    result.power_margin_kw=p.installed_shaft_kw-result.required_shaft_kw;
    result.machinery_mass_kg=p.installed_shaft_kw*p.machinery_kg_per_kw;result.fuel_mass_kg=p.fuel_kg;
    // 航速搜索限制在模型可用区间；达到上界且功率有余量时只返回下界。
    double limit=(resistance.allow_extrapolation?0.65:0.4)*std::sqrt(g*hull.length_m)/knot;
    double previousSpeed=0,previousPower=0;bool crossed=false;
    result.curve.push_back({0,0,0});
    for(int i=1;i<=80;++i) {
        double k=limit*i/80;auto r=holtrop_1982(hull,resistance,k,rho,nu);
        double power=r.effective_kw*(1+p.sea_margin)/p.propulsive_efficiency;
        result.curve.push_back({k,r.total_n/1000,power});
        if(!crossed&&previousPower<=p.installed_shaft_kw&&power>=p.installed_shaft_kw) {
            double lo=previousSpeed,hi=k;
            for(int j=0;j<50;++j){double mid=(lo+hi)/2;if(shaft(mid)<p.installed_shaft_kw)lo=mid;else hi=mid;}
            result.attainable_speed_knots=(lo+hi)/2;crossed=true;
        }
        previousSpeed=k;previousPower=power;
    }
    if(!crossed){result.attainable_speed_knots=limit;result.speed_is_lower_bound=true;}
    if(p.cruise_knots<=limit) {
        result.cruise_shaft_kw=shaft(p.cruise_knots);
        result.cruise_feasible=result.cruise_shaft_kw<=p.installed_shaft_kw;
        if(result.cruise_feasible) {
            result.cruise_fuel_kg_h=fuel_rate(p,result.cruise_shaft_kw);
            if(result.cruise_fuel_kg_h>0)result.endurance_h=p.fuel_kg*(1-p.reserve_fraction)/result.cruise_fuel_kg_h;
            result.range_nm=result.endurance_h*p.cruise_knots;
        }
    }
    return result;
}
}

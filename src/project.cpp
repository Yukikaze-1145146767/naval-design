#include "naval/project.hpp"
#include "naval/stability.hpp"
#include "naval/strength.hpp"
#include <QFile>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>
#include <stdexcept>

namespace naval {
QByteArray serialize_loads(const Design& d) {
    try {
        auto r=longitudinal_loads(d);QJsonArray points;
        for(auto p:r.points)points.append(QJsonObject{{"x_m",p.x_m},{"buoyancy_mass_kg",p.buoyancy_mass_kg},{"weight_mass_kg",p.weight_mass_kg},{"shear_n",p.shear_n},{"vertical_load_axial_projection_n",p.vertical_load_axial_projection_n},{"bending_moment_nm",p.bending_moment_nm},{"before_point_load",p.before_point_load}});
        return QJsonDocument(QJsonObject{{"available",true},{"condition","calm_water_free_trim_beam_equivalent"},{"points",points},
            {"sampled_max_abs_shear_n",r.sampled_max_abs_shear_n},{"sampled_max_abs_bending_nm",r.sampled_max_abs_bending_nm},
            {"end_shear_residual_n",r.end_shear_residual_n},{"end_moment_residual_nm",r.end_moment_residual_nm},
            {"limitations","浮力等效竖向分布的静水梁模型，不是三维水压或应力解；未计波浪。length_m>0 为以重心为中心的纵向均布，0 为集中载荷；自动动力、燃料和装甲重量按集中载荷计入。弯矩取艏侧等效载荷对剖面龙骨基点的力矩，不是许用强度评分。轴向分量仅为竖向等效载荷的投影，不含剖面水压力。"}}).toJson();
    }catch(const std::invalid_argument& e){return QJsonDocument(QJsonObject{{"available",false},{"error",QString::fromUtf8(e.what())}}).toJson();}
}
QByteArray serialize_stability(const Design& d) {
    QJsonArray points;auto analysis=analyze_stability(d);
    for(const auto& p:analysis.points) {
        QJsonArray names;for(const auto& name:p.immersed_openings)names.append(QString::fromStdString(name));
        points.append(QJsonObject{{"angle_deg",p.angle_deg},{"gz_m",p.gz_m},{"waterplane_offset_m",p.waterplane_offset_m},{"volume_m3",p.volume_m3},{"tcb_m",p.tcb_m},{"kb_m",p.kb_m},{"mass_residual_kg",p.mass_residual_kg},{"deck_edge_immersed",p.deck_edge_immersed},
            {"opening_clearance_m",d.openings.empty()?QJsonValue():QJsonValue(p.opening_clearance_m)},{"immersed_openings",names},
            {"beyond_downflooding",analysis.downflooding_angle_deg && p.angle_deg>=*analysis.downflooding_angle_deg}});
    }
    return QJsonDocument(QJsonObject{{"model_version","0.4.0"},{"condition","fixed_zero_trim_sealed_hull"},{"points",points},
        {"openings_assessed",!d.openings.empty()},{"downflooding_angle_deg",analysis.downflooding_angle_deg?QJsonValue(*analysis.downflooding_angle_deg):QJsonValue()},
        {"crossing_bracket_start_deg",analysis.downflooding_angle_deg?QJsonValue(analysis.bracket_start_deg):QJsonValue()},
        {"crossing_bracket_end_deg",analysis.downflooding_angle_deg?QJsonValue(analysis.bracket_end_deg):QJsonValue()},
        {"limitations","固定零纵倾、固定重量重心，不含液舱重分布。所列开口均按不可关闭的下缘点计算；首次检测到的 5° 区间内细化进水角，可能漏掉区间内短暂浸水。进水后的 GZ 是密闭船体诊断值，不能作完整稳性结论；未列开口代表未评估。"}}).toJson();
}
namespace {
double number(const QJsonObject& o,const char* key) {
    auto v=o.value(QLatin1String(key));
    if(!v.isDouble() || !std::isfinite(v.toDouble())) throw std::invalid_argument(std::string("Missing or invalid number: ")+key);
    return v.toDouble();
}
std::string string(const QJsonObject& o,const char* key) {
    auto v=o.value(QLatin1String(key));
    if(!v.isString() || v.toString().trimmed().isEmpty()) throw std::invalid_argument(std::string("Missing or empty string: ")+key);
    return v.toString().toStdString();
}
QJsonArray array(const QJsonObject& o,const char* key) {
    auto v=o.value(QLatin1String(key));
    if(!v.isArray()) throw std::invalid_argument(std::string("Missing array: ")+key);
    return v.toArray();
}
QJsonObject object(QJsonValue v) {
    if(!v.isObject()) throw std::invalid_argument("Expected a JSON object.");
    return v.toObject();
}
bool boolean(const QJsonObject& o,const char* key) {
    if(!o.value(key).isBool()) throw std::invalid_argument(std::string("Missing boolean: ")+key);
    return o.value(key).toBool();
}
int count(const QJsonObject& o,const char* key,int maximum) {
    double v=number(o,key);if(v<0||v>maximum||v!=std::floor(v))throw std::invalid_argument(std::string("Invalid integer count: ")+key);
    return static_cast<int>(v);
}
#define ARM_FIELDS(X) X(caliber_mm) X(mount_mass_kg) X(round_mass_kg) X(x_m) X(y_m) X(z_m) X(length_m) X(magazine_x_m) X(magazine_y_m) X(magazine_z_m) X(magazine_length_m)
#define RES_FIELDS(X) X(stern_coefficient) X(appendage_area_m2) X(appendage_factor) X(bulb_area_m2) X(bulb_center_z_m) X(roughness_m)
#define PROP_FIELDS(X) X(installed_shaft_kw) X(propulsive_efficiency) X(transmission_efficiency) X(sea_margin) X(machinery_kg_per_kw) X(machinery_x_m) X(machinery_z_m) X(fuel_kg) X(fuel_x_m) X(fuel_z_m) X(reserve_fraction) X(auxiliary_kw) X(auxiliary_sfc_kg_kwh) X(cruise_knots)
}
Design parse_project(const QByteArray& bytes) {
    if(bytes.size()>16*1024*1024) throw std::invalid_argument("Project exceeds the 16 MiB limit.");
    QJsonParseError error; auto doc=QJsonDocument::fromJson(bytes,&error);
    if(error.error!=QJsonParseError::NoError || !doc.isObject()) throw std::invalid_argument("Invalid JSON project: "+error.errorString().toStdString());
    auto o=doc.object();
    const double version=number(o,"version");
    if(string(o,"format")!="naval-design" || version<1 || version>5 || version!=std::floor(version)) throw std::invalid_argument("Unsupported project format/version.");
    Design d; d.name=string(o,"name");
    auto year=number(o,"year");
    if(year!=std::floor(year)||year<1890||year>1950) throw std::invalid_argument("Year must be an integer in 1890..1950.");
    d.year=static_cast<int>(year);
    d.water_density_kg_m3=number(o,"water_density_kg_m3");
    d.kinematic_viscosity_m2_s=number(o,"kinematic_viscosity_m2_s");
    d.speed_knots=number(o,"speed_knots");
    auto stations=array(o,"stations");
    if(stations.size()>401) throw std::invalid_argument("Maximum 401 stations.");
    for(auto value:stations) {
        auto s=object(value); Station station{number(s,"x_m"),{}};
        auto offsets=array(s,"offsets");
        if(offsets.size()>201) throw std::invalid_argument("Maximum 201 vertical offsets per station.");
        for(auto row:offsets) {
            auto p=object(row); station.offsets.push_back({number(p,"z_m"),number(p,"half_breadth_m")});
        }
        d.hull.stations.push_back(station);
    }
    for(auto value:array(o,"weights")) {
        auto w=object(value);
        d.weights.push_back({string(w,"name"),number(w,"mass_kg"),number(w,"x_m"),number(w,"y_m"),number(w,"z_m"),version>=4?number(w,"length_m"):0});
    }
    for(auto value:array(o,"tank_free_surfaces")) {
        auto t=object(value);
        d.tanks.push_back({string(t,"name"),number(t,"liquid_density_kg_m3"),number(t,"transverse_second_moment_m4")});
    }
    if(version>=2) {
        auto r=object(o["resistance"]); d.resistance.enabled=boolean(r,"enabled");
        d.resistance.allow_extrapolation=boolean(r,"allow_extrapolation");
#define READ_R(k) d.resistance.k=number(r,#k);
        RES_FIELDS(READ_R)
#undef READ_R
        auto p=object(o["propulsion"]);d.propulsion.enabled=boolean(p,"enabled");d.propulsion.type=string(p,"type");
#define READ_P(k) d.propulsion.k=number(p,#k);
        PROP_FIELDS(READ_P)
#undef READ_P
        d.propulsion.fuel_curve.clear();
        for(auto v:array(p,"fuel_curve")) { auto f=object(v);d.propulsion.fuel_curve.push_back({number(f,"load_fraction"),number(f,"kg_per_kwh")}); }
        for(auto v:array(o,"armour")) { auto a=object(v);d.armour.push_back({string(a,"name"),number(a,"area_m2"),number(a,"thickness_mm"),number(a,"density_kg_m3"),number(a,"x_m"),number(a,"y_m"),number(a,"z_m")}); }
    }
    if(version>=3)for(auto v:array(o,"openings")) {
        auto p=object(v);d.openings.push_back({string(p,"name"),number(p,"x_m"),number(p,"y_m"),number(p,"z_m")});
    }
    if(version>=5)for(auto v:array(o,"armament")) {
        auto p=object(v);Armament a;a.name=string(p,"name");a.source_note=string(p,"source_note");
        a.mount_count=count(p,"mount_count",1000);a.barrels_per_mount=count(p,"barrels_per_mount",16);a.rounds_per_barrel=count(p,"rounds_per_barrel",100000);
#define READ_A(k) a.k=number(p,#k);
        ARM_FIELDS(READ_A)
#undef READ_A
        d.armament.push_back(a);
    }
    validate(d); return d;
}
QByteArray serialize_project(const Design& d) {
    validate(d); QJsonArray stations,weights,tanks;
    for(const auto& s:d.hull.stations) {
        QJsonArray offsets;
        for(auto p:s.offsets) offsets.append(QJsonObject{{"z_m",p.z_m},{"half_breadth_m",p.half_breadth_m}});
        stations.append(QJsonObject{{"x_m",s.x_m},{"offsets",offsets}});
    }
    for(const auto& w:d.weights) weights.append(QJsonObject{{"name",QString::fromStdString(w.name)},{"mass_kg",w.mass_kg},{"x_m",w.x_m},{"y_m",w.y_m},{"z_m",w.z_m},{"length_m",w.length_m}});
    for(const auto& t:d.tanks) tanks.append(QJsonObject{{"name",QString::fromStdString(t.name)},{"liquid_density_kg_m3",t.liquid_density_kg_m3},{"transverse_second_moment_m4",t.transverse_second_moment_m4}});
    QJsonObject resistance{{"enabled",d.resistance.enabled},{"allow_extrapolation",d.resistance.allow_extrapolation}};
#define WRITE_R(k) resistance[#k]=d.resistance.k;
    RES_FIELDS(WRITE_R)
#undef WRITE_R
    QJsonObject propulsion{{"enabled",d.propulsion.enabled},{"type",QString::fromStdString(d.propulsion.type)}};
#define WRITE_P(k) propulsion[#k]=d.propulsion.k;
    PROP_FIELDS(WRITE_P)
#undef WRITE_P
    QJsonArray fuel,armour,openings,armament;
    for(const auto& a:d.armament) {
        QJsonObject p{{"name",QString::fromStdString(a.name)},{"source_note",QString::fromStdString(a.source_note)},{"mount_count",a.mount_count},{"barrels_per_mount",a.barrels_per_mount},{"rounds_per_barrel",a.rounds_per_barrel}};
#define WRITE_A(k) p[#k]=a.k;
        ARM_FIELDS(WRITE_A)
#undef WRITE_A
        armament.append(p);
    }
    for(const auto& p:d.openings)openings.append(QJsonObject{{"name",QString::fromStdString(p.name)},{"x_m",p.x_m},{"y_m",p.y_m},{"z_m",p.z_m}});
    for(auto f:d.propulsion.fuel_curve) fuel.append(QJsonObject{{"load_fraction",f.load_fraction},{"kg_per_kwh",f.kg_per_kwh}});
    propulsion["fuel_curve"]=fuel;
    for(const auto& a:d.armour) armour.append(QJsonObject{{"name",QString::fromStdString(a.name)},{"area_m2",a.area_m2},{"thickness_mm",a.thickness_mm},{"density_kg_m3",a.density_kg_m3},{"x_m",a.x_m},{"y_m",a.y_m},{"z_m",a.z_m}});
    return QJsonDocument(QJsonObject{{"format","naval-design"},{"version",5},{"name",QString::fromStdString(d.name)},{"openings",openings},{"armament",armament},
        {"resistance",resistance},{"propulsion",propulsion},{"armour",armour},
        {"year",d.year},{"water_density_kg_m3",d.water_density_kg_m3},{"kinematic_viscosity_m2_s",d.kinematic_viscosity_m2_s},
        {"speed_knots",d.speed_knots},{"stations",stations},{"weights",weights},{"tank_free_surfaces",tanks}}).toJson();
}
Design load_project(const QString& path) {
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly)) throw std::runtime_error(file.errorString().toStdString());
    if(file.size()>16*1024*1024) throw std::invalid_argument("Project exceeds the 16 MiB limit.");
    return parse_project(file.readAll());
}
void save_project(const QString& path,const Design& d) {
    auto bytes=serialize_project(d); QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())
        throw std::runtime_error("Could not save project: "+file.errorString().toStdString());
}
QByteArray serialize_result(const Design& d,const Result& r) {
    QJsonArray warnings; for(const auto& w:r.warnings) warnings.append(QString::fromStdString(w));
    QJsonObject hydro{{"volume_m3",r.hydro.volume_m3},{"lcb_m",r.hydro.lcb_m},{"kb_m",r.hydro.kb_m},
        {"waterplane_area_m2",r.hydro.waterplane_area_m2},{"lcf_m",r.hydro.lcf_m},{"wetted_area_m2",r.hydro.wetted_area_m2},
        {"transverse_second_moment_m4",r.hydro.transverse_second_moment_m4},{"longitudinal_second_moment_m4",r.hydro.longitudinal_second_moment_m4}};
    QJsonValue resistance,powering,trim;
    if(r.trim) {
        const auto& v=*r.trim;QJsonObject o{{"condition","free_trim_zero_heel"}};
#define T_FIELD(k) o[#k]=v.k;
        T_FIELD(mid_draught_m) T_FIELD(forward_draught_m) T_FIELD(aft_draught_m) T_FIELD(slope) T_FIELD(angle_deg) T_FIELD(volume_m3) T_FIELD(lcb_m) T_FIELD(kb_m) T_FIELD(mass_residual_kg) T_FIELD(moment_residual_nm) T_FIELD(longitudinally_stable) T_FIELD(iterations)
#undef T_FIELD
        trim=o;
    }
    if(r.resistance) {
        const auto& v=*r.resistance;QJsonObject o;
#define R_FIELD(k) o[#k]=v.k;
        R_FIELD(friction_n) R_FIELD(viscous_n) R_FIELD(appendage_n) R_FIELD(wave_n) R_FIELD(bulb_n) R_FIELD(transom_n) R_FIELD(correlation_n) R_FIELD(total_n) R_FIELD(effective_kw) R_FIELD(form_factor) R_FIELD(entrance_angle_deg) R_FIELD(block_coefficient) R_FIELD(prismatic_coefficient) R_FIELD(froude_number)
#undef R_FIELD
        resistance=o;
    }
    if(r.powering) {
        const auto& v=*r.powering;QJsonObject o;
#define P_FIELD(k) o[#k]=v.k;
        P_FIELD(required_shaft_kw) P_FIELD(brake_kw) P_FIELD(power_margin_kw) P_FIELD(machinery_mass_kg) P_FIELD(fuel_mass_kg) P_FIELD(cruise_shaft_kw) P_FIELD(cruise_fuel_kg_h) P_FIELD(endurance_h) P_FIELD(range_nm) P_FIELD(attainable_speed_knots) P_FIELD(cruise_feasible) P_FIELD(speed_is_lower_bound)
#undef P_FIELD
        QJsonArray curve;for(auto c:v.curve) curve.append(QJsonObject{{"speed_knots",c.speed_knots},{"resistance_kn",c.resistance_kn},{"shaft_kw",c.shaft_kw}});
        o["curve"]=curve;powering=o;
    }
    return QJsonDocument(QJsonObject{{"model_version","0.4.0"},{"name",QString::fromStdString(d.name)},
        {"resistance",resistance},{"powering",powering},{"resistance_status",QString::fromStdString(r.resistance_status)},
        {"trim",trim},{"trim_status",QString::fromStdString(r.trim_status)},
        {"machinery_mass_kg",r.machinery_mass_kg},{"fuel_mass_kg",r.fuel_mass_kg},{"armour_mass_kg",r.armour_mass_kg},
        {"armament_mass_kg",r.armament_mass_kg},{"ammunition_mass_kg",r.ammunition_mass_kg},{"gun_barrels",r.gun_barrels},
        {"condition","level_upright"},{"mass_kg",r.mass_kg},{"draught_m",r.draught_m},{"lcg_m",r.lcg_m},
        {"tcg_m",r.tcg_m},{"kg_m",r.kg_m},{"gm_transverse_m",r.gm_transverse_m},{"gm_longitudinal_m",r.gm_longitudinal_m},
        {"free_surface_correction_m",r.free_surface_correction_m},{"trim_moment_nm",r.trim_moment_nm},
        {"mass_residual_kg",r.mass_residual_kg},{"hydrostatics",hydro},{"reynolds_number",r.reynolds_number},
        {"froude_number",r.froude_number},{"friction_resistance_n",r.friction_resistance_n},
        {"friction_effective_power_w",r.friction_effective_power_w},{"warnings",warnings}}).toJson();
}
}

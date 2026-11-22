#include "naval/project.hpp"
#include "naval/strength.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace naval;
namespace {
void near(double actual,double expected,double tolerance=1e-9) {
    if(!std::isfinite(actual)||std::abs(actual-expected)>tolerance)
        throw std::runtime_error("expected "+std::to_string(expected)+", got "+std::to_string(actual));
}
void rejects(const std::function<void()>& f) {
    bool rejected=false;
    try {f();} catch(const std::invalid_argument&) {rejected=true;}
    if(!rejected)throw std::runtime_error("Invalid input was accepted");
}
Design box() {
    Design d;d.hull.stations={{0,{{0,5},{10,5}}},{100,{{0,5},{10,5}}}};
    d.weights={{"船体与设备",5125000,50,0,4}};return d;
}
Armament two_mounts() {
    Armament a;
    a.name="双联装主炮组";
    a.source_note="用户输入：整座重量与每发完整弹药重量，未经历史校准";
    a.mount_count=2;a.barrels_per_mount=3;a.rounds_per_barrel=100;
    a.caliber_mm=203;a.mount_mass_kg=20000;a.round_mass_kg=60;
    a.x_m=40;a.y_m=0;a.z_m=12;a.length_m=0;
    a.magazine_x_m=60;a.magazine_y_m=0;a.magazine_z_m=2;a.magazine_length_m=0;
    return a;
}
QJsonObject json_of(const Design& d) {return QJsonDocument::fromJson(serialize_project(d)).object();}
void remove_v1_sections(QJsonObject& o) {o.remove("resistance");o.remove("propulsion");o.remove("armour");}
}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    int failures=0;
    auto test=[&](const char* name,auto fn) {
        try {fn();std::cout<<"PASS "<<name<<'\n';}
        catch(const std::exception& e) {++failures;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}
    };
    test("JSON round trip, numeric preservation and reports",[]{
        auto d=example_design();d.name="测试舰 / Δ";
        d.armour={{"装甲",100,100,7850,60,0,5}};
        d.openings={{"舷侧开口",60,5,9}};
        d.armament={two_mounts()};
        auto bytes=serialize_project(d);auto copy=parse_project(bytes);
        if(copy.name!=d.name||copy.hull.stations.size()!=d.hull.stations.size())throw std::runtime_error("Round trip failed");
        if(std::abs(evaluate(d).draught_m-evaluate(copy).draught_m)>1e-10)throw std::runtime_error("Results changed on round trip");
        if(copy.armour.size()!=1||!copy.resistance.enabled||!copy.propulsion.enabled||copy.propulsion.fuel_curve.size()!=4)throw std::runtime_error("Version 2 fields lost");
        if(copy.openings.size()!=1||copy.openings[0].name!=d.openings[0].name||copy.openings[0].y_m!=5)throw std::runtime_error("Opening fields lost");
        if(copy.weights[0].length_m!=96)throw std::runtime_error("Weight distribution lost");
        if(copy.armament.size()!=1||copy.armament[0].name!=d.armament[0].name)throw std::runtime_error("Armament lost on round trip");
        auto report=QJsonDocument::fromJson(serialize_result(d,evaluate(d))).object();
        if(!report["resistance"].isObject()||!report["powering"].isObject())throw std::runtime_error("Missing powering report");
        if(!report["trim"].isObject()||report["trim"].toObject()["condition"]!="free_trim_zero_heel")throw std::runtime_error("Missing separate trim condition");
        auto stability=QJsonDocument::fromJson(serialize_stability(d)).object();
        if(stability["points"].toArray().size()!=19||stability["condition"]!="fixed_zero_trim_sealed_hull")throw std::runtime_error("Missing stability report condition");
        auto loads=QJsonDocument::fromJson(serialize_loads(d)).object();
        if(!loads["available"].toBool()||loads["points"].toArray().size()<100)throw std::runtime_error("Missing load report");
        auto bad=json_of(d);bad["version"]=99;
        rejects([&]{parse_project(QJsonDocument(bad).toJson());});
        auto nullSpeed=json_of(d);nullSpeed["speed_knots"]=QJsonValue();
        rejects([&]{parse_project(QJsonDocument(nullSpeed).toJson());});
        rejects([]{parse_project("{}");});
        rejects([]{parse_project("not json");});
    });
    test("armament mass, moments and barrel count",[]{
        auto d=box();const double baseMass=5125000;auto base=evaluate(d);
        d.armament={two_mounts()};auto r=evaluate(d);
        const double expectedMass=baseMass+76000;
        near(r.armament_mass_kg,40000);
        near(r.ammunition_mass_kg,36000);
        near(r.gun_barrels,6);
        near(r.mass_kg,expectedMass,1e-6);
        near(r.mass_kg-base.mass_kg,76000,1e-6);
        near(r.lcg_m,(baseMass*50+40000*40+36000*60)/expectedMass,1e-9);
        near(r.kg_m,(baseMass*4+40000*12+36000*2)/expectedMass,1e-9);
        near(r.draught_m,expectedMass/1025000.0,1e-10);
        auto weights=effective_weights(d);
        int armWeights=0;
        for(const auto& w:weights) {
            if(w.name=="双联装主炮组 / 炮座") {
                near(w.mass_kg,40000);near(w.x_m,40);near(w.y_m,0);near(w.z_m,12);near(w.length_m,0);++armWeights;
            } else if(w.name=="双联装主炮组 / 弹药") {
                near(w.mass_kg,36000);near(w.x_m,60);near(w.z_m,2);++armWeights;
            }
        }
        if(armWeights!=2)throw std::runtime_error("Effective weights did not receive both armament parts");
        if(!r.trim)throw std::runtime_error("Trim did not converge with armament: "+r.trim_status);
    });
    test("mount and magazine positions change LCG, KG, trim and loads",[]{
        auto d1=box();d1.armament={two_mounts()};
        auto d2=d1;d2.armament[0].x_m=70;d2.armament[0].z_m=16;
        auto d3=d1;d3.armament[0].magazine_x_m=20;d3.armament[0].magazine_z_m=6;
        auto r1=evaluate(d1),r2=evaluate(d2),r3=evaluate(d3);
        if(!(r2.lcg_m>r1.lcg_m))throw std::runtime_error("Aft mount did not move LCG aft");
        if(!(r3.lcg_m<r1.lcg_m))throw std::runtime_error("Forward magazine did not move LCG forward");
        if(!(r2.kg_m>r1.kg_m))throw std::runtime_error("Raised mount did not raise KG");
        near(r1.draught_m,r2.draught_m,1e-12);near(r1.draught_m,r3.draught_m,1e-12);
        if(!r1.trim||!r2.trim||!r3.trim)throw std::runtime_error("Trim did not converge for a position change");
        if(!(r2.trim->slope>r1.trim->slope))throw std::runtime_error("Aft mount did not increase stern-down trim");
        if(!(r3.trim->slope<r1.trim->slope))throw std::runtime_error("Forward magazine did not increase bow-down trim");
        auto l1=longitudinal_loads(d1),l3=longitudinal_loads(d3);
        if(std::abs(l1.sampled_max_abs_bending_nm-l3.sampled_max_abs_bending_nm)<1e-3)
            throw std::runtime_error("Armament position did not change the load curve");
    });
    test("zero rounds add no zero-mass weight",[]{
        auto d=box();auto a=two_mounts();a.rounds_per_barrel=0;a.round_mass_kg=0;d.armament={a};
        int ammo=0;
        for(const auto& w:effective_weights(d))if(w.name.find("弹药")!=std::string::npos)++ammo;
        if(ammo!=0)throw std::runtime_error("Zero rounds created an ammunition weight");
        auto r=evaluate(d);
        near(r.ammunition_mass_kg,0);
        near(r.mass_kg,5125000+40000,1e-6);
        near(r.gun_barrels,6);
        if(!r.trim)throw std::runtime_error("Trim did not converge with zero rounds");
    });
    test("invalid armament and overflow rejected",[]{
        auto base=box();base.armament={two_mounts()};
        auto mutate=[&](auto change) {auto d=base;change(d.armament[0]);rejects([&]{evaluate(d);});};
        mutate([](Armament& a){a.mount_count=0;});
        mutate([](Armament& a){a.mount_count=1001;});
        mutate([](Armament& a){a.barrels_per_mount=0;});
        mutate([](Armament& a){a.barrels_per_mount=17;});
        mutate([](Armament& a){a.rounds_per_barrel=-1;});
        mutate([](Armament& a){a.rounds_per_barrel=100001;});
        mutate([](Armament& a){a.mount_mass_kg=-1;});
        mutate([](Armament& a){a.round_mass_kg=-1;});
        mutate([](Armament& a){a.round_mass_kg=std::numeric_limits<double>::quiet_NaN();});
        mutate([](Armament& a){a.mount_mass_kg=std::numeric_limits<double>::infinity();});
        mutate([](Armament& a){a.name.clear();});
        mutate([](Armament& a){a.source_note.clear();});
        mutate([](Armament& a){a.source_note="   ";});
        mutate([](Armament& a){a.caliber_mm=0;});
        mutate([](Armament& a){a.x_m=std::numeric_limits<double>::quiet_NaN();});
        mutate([](Armament& a){a.length_m=-1;});
        mutate([](Armament& a){a.magazine_length_m=-1;});
        mutate([](Armament& a){a.mount_mass_kg=1e308;a.mount_count=1000;});
        mutate([](Armament& a){a.round_mass_kg=1e308;a.mount_count=1000;a.rounds_per_barrel=100000;});
    });
    test("v5 stores every armament field and v1-v4 migrate empty",[]{
        auto d=example_design();auto a=two_mounts();a.length_m=8;a.magazine_length_m=12;d.armament={a};
        auto bytes=serialize_project(d);auto obj=QJsonDocument::fromJson(bytes).object();
        if(obj["version"].toInt()!=5)throw std::runtime_error("Serializer did not write version 5");
        auto copy=parse_project(bytes);
        if(copy.armament.size()!=1)throw std::runtime_error("Armament missing after round trip");
        const auto& c=copy.armament[0];
        if(c.name!=a.name||c.source_note!=a.source_note||c.mount_count!=a.mount_count
            ||c.barrels_per_mount!=a.barrels_per_mount||c.rounds_per_barrel!=a.rounds_per_barrel)
            throw std::runtime_error("Armament text or count fields lost");
        near(c.caliber_mm,a.caliber_mm);near(c.mount_mass_kg,a.mount_mass_kg);near(c.round_mass_kg,a.round_mass_kg);
        near(c.x_m,a.x_m);near(c.y_m,a.y_m);near(c.z_m,a.z_m);near(c.length_m,a.length_m);
        near(c.magazine_x_m,a.magazine_x_m);near(c.magazine_y_m,a.magazine_y_m);
        near(c.magazine_z_m,a.magazine_z_m);near(c.magazine_length_m,a.magazine_length_m);
        for(int version=1;version<=4;++version) {
            auto legacy=obj;legacy["version"]=version;
            if(version<2)remove_v1_sections(legacy);
            auto migrated=parse_project(QJsonDocument(legacy).toJson());
            if(!migrated.armament.empty())throw std::runtime_error("Version "+std::to_string(version)+" migration invented armament");
            if(version<3&&!migrated.openings.empty())throw std::runtime_error("Legacy migration invented openings");
            if(version<4&&migrated.weights[0].length_m!=0)throw std::runtime_error("Legacy migration guessed weight distribution");
            if(version==4&&migrated.weights[0].length_m!=96)throw std::runtime_error("Version 4 weight distribution lost");
        }
        auto bad=obj;bad["version"]=99;
        rejects([&]{parse_project(QJsonDocument(bad).toJson());});
        bad=obj;bad["version"]=1.5;
        rejects([&]{parse_project(QJsonDocument(bad).toJson());});
        bad=obj;auto array=bad["armament"].toArray();auto record=array[0].toObject();
        record["mount_count"]=1.5;array[0]=record;bad["armament"]=array;
        rejects([&]{parse_project(QJsonDocument(bad).toJson());});
        bad=obj;array=bad["armament"].toArray();record=array[0].toObject();
        record.remove("source_note");array[0]=record;bad["armament"]=array;
        rejects([&]{parse_project(QJsonDocument(bad).toJson());});
    });
    test("armament distribution endpoints must stay finite at persistence boundary",[]{
        for(bool magazine:{false,true}) {
            auto d=box();auto a=two_mounts();
            if(magazine) {a.magazine_x_m=1.5e308;a.magazine_length_m=1.5e308;}
            else {a.x_m=1.5e308;a.length_m=1.5e308;}
            d.armament={a};
            rejects([&]{validate(d);});
            rejects([&]{serialize_project(d);});
        }
    });
    test("armament spans outside the hull are rejected by loads, not extrapolated",[]{
        auto d=box();auto a=two_mounts();a.length_m=8;d.armament={a};
        auto loads=longitudinal_loads(d);
        if(loads.sampled_max_abs_bending_nm<=0)throw std::runtime_error("Missing load curve");
        if(!std::isfinite(loads.end_shear_residual_n)||std::abs(loads.end_shear_residual_n)>0.01)
            throw std::runtime_error("End shear did not close");
        auto span=box();auto b=two_mounts();b.length_m=120;span.armament={b};
        if(evaluate(span).mass_kg<=5125000)throw std::runtime_error("Evaluation should still count the armament mass");
        rejects([&]{longitudinal_loads(span);});
        auto outboard=box();auto c=two_mounts();c.x_m=150;c.magazine_x_m=60;outboard.armament={c};
        rejects([&]{longitudinal_loads(outboard);});
        auto report=QJsonDocument::fromJson(serialize_loads(d)).object();
        if(!report["available"].toBool()||report["points"].toArray().size()<100)throw std::runtime_error("Armament load report missing");
        auto result=QJsonDocument::fromJson(serialize_result(d,evaluate(d))).object();
        near(result["armament_mass_kg"].toDouble(),40000);
        near(result["ammunition_mass_kg"].toDouble(),36000);
        near(result["gun_barrels"].toDouble(),6);
    });
    test("atomic save and load preserve armament on a Unicode path",[]{
        auto d=example_design();d.armament={two_mounts()};
        QTemporaryDir dir(QCoreApplication::applicationDirPath()+"/test-project-XXXXXX");
        if(!dir.isValid())throw std::runtime_error("Cannot create test directory");
        auto path=dir.path()+"/设计-武备.json";save_project(path,d);
        auto loaded=load_project(path);
        if(loaded.name!=d.name||loaded.armament.size()!=1)throw std::runtime_error("Unicode path or armament lost");
        if(loaded.armament[0].name!=d.armament[0].name||loaded.armament[0].mount_count!=2)
            throw std::runtime_error("Armament values changed on disk round trip");
        near(evaluate(loaded).mass_kg,evaluate(d).mass_kg,1e-6);
    });
    return failures?1:0;
}

#include "naval/controller.hpp"
#include <QJsonDocument>
#include <cmath>
#include <QJsonObject>
#include <QSaveFile>
Controller::Controller(QObject* parent):QObject(parent) {
    generateShip(120,16,10,6,0.55,0.9,0.4,0.4,0,5);
}
void Controller::fail(const std::exception& e) {
    // Keep the last successful snapshot so the UI can keep showing the previous
    // revision while marking the edited inputs stale; never blank results on a
    // single invalid edit.
    error_=QString::fromUtf8(e.what());status_="操作失败";
    emit statusChanged();
}
bool Controller::refreshBase(const QString& json) {
    try {
        if(json==last_json_&&!base_result_.isEmpty()) {
            error_.clear();status_="计算完成 · 平浮状态 · SI 单位";
            emit statusChanged();return true;
        }
        auto d=naval::parse_project(json.toUtf8());auto r=naval::evaluate(d);
        base_result_=QJsonDocument::fromJson(naval::serialize_result(d,r)).object().toVariantMap();
        result_=base_result_;last_json_=json;++revision_;
        error_.clear();status_="计算完成 · 平浮状态 · SI 单位";
        emit resultChanged();emit statusChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}
bool Controller::calculate(const QString& json) {
    return refreshBase(json);
}
bool Controller::generate(double length,double beam,double depth,double massTonnes,double kg) {
    try {
        auto d=naval::example_design();d.hull=naval::make_wigley(length,beam,depth);
        d.propulsion.machinery_x_m=length/2;d.propulsion.fuel_x_m=length/2;
        const double machinery=d.propulsion.installed_shaft_kw*d.propulsion.machinery_kg_per_kw;
        const double base=massTonnes*1000-machinery-d.propulsion.fuel_kg;
        if(base<=0)throw std::invalid_argument("Total mass must exceed machinery and fuel mass.");
        const double baseKg=(massTonnes*1000*kg-machinery*d.propulsion.machinery_z_m-d.propulsion.fuel_kg*d.propulsion.fuel_z_m)/base;
        if(!std::isfinite(baseKg)||baseKg<=0)
            throw std::invalid_argument("目标重量与 KG 使剩余船体重量重心非正；请调整总重量或 KG");
        d.weights={{"船体与设备（不含自动计入的动力、燃料）",std::round(base),length/2,0,std::round(baseKg*1000)/1000,length*0.8}};
        auto text=QString::fromUtf8(naval::serialize_project(d));
        if(!refreshBase(text))return false;
        text_=text;last_json_=text;emit projectChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}
bool Controller::calculateStability(const QString& json) {
    try {
        // Optional result partitions only invalidate when the project text changed.
        if(json!=last_json_||base_result_.isEmpty())if(!refreshBase(json))return false;
        auto d=naval::parse_project(json.toUtf8());
        result_["stability"]=QJsonDocument::fromJson(naval::serialize_stability(d)).object().toVariantMap();
        error_.clear();status_="密闭船体 GZ 曲线计算完成 · 固定零纵倾";emit resultChanged();emit statusChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}
bool Controller::calculateLoads(const QString& json) {
    try {
        if(json!=last_json_||base_result_.isEmpty())if(!refreshBase(json))return false;
        auto d=naval::parse_project(json.toUtf8());
        result_["longitudinal_loads"]=QJsonDocument::fromJson(naval::serialize_loads(d)).object().toVariantMap();
        error_.clear();status_="静水纵向载荷计算完成";emit resultChanged();emit statusChanged();return true;
    }catch(const std::exception& e){fail(e);return false;}
}
bool Controller::load(const QUrl& url) {
    try {
        auto d=naval::load_project(url.toLocalFile());
        const auto text=QString::fromUtf8(naval::serialize_project(d));
        if(!refreshBase(text))return false;
        text_=text;last_json_=text;emit projectChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}
bool Controller::generateShip(double length,double beam,double depth,double draught,double cb,double cm,double entrance,double run,double transom,double kg) {
    try {
        auto d=naval::example_design();d.name="参数化概念舰船";
        d.hull=naval::make_parametric_hull({length,beam,depth,draught,cb,cm,entrance,run,transom});
        auto hydro=naval::hydrostatics(d.hull,draught);
        double total=hydro.volume_m3*d.water_density_kg_m3;
        const double lcbRounded=std::round(hydro.lcb_m*1e6)/1e6;
        d.propulsion.machinery_x_m=lcbRounded;d.propulsion.fuel_x_m=lcbRounded;
        const double machinery=d.propulsion.installed_shaft_kw*d.propulsion.machinery_kg_per_kw;
        const double base=total-machinery-d.propulsion.fuel_kg;
        if(base<=0)throw std::invalid_argument("设计排水量小于默认动力与燃料重量，请增大船体或使用完整项目编辑实际设备");
        const double baseKg=(total*kg-machinery*d.propulsion.machinery_z_m-d.propulsion.fuel_kg*d.propulsion.fuel_z_m)/base;
        if(!std::isfinite(baseKg)||baseKg<=0)
            throw std::invalid_argument("目标重量与 KG 使剩余船体重量重心非正；请调整总重量或 KG");
        d.weights={{"船体与设备（按目标排水量分配，需细化）",std::round(base),std::round(hydro.lcb_m*1e6)/1e6,0,std::round(baseKg*1000)/1000,length*0.8}};
        auto text=QString::fromUtf8(naval::serialize_project(d));
        if(!refreshBase(text))return false;
        text_=text;last_json_=text;emit projectChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}
bool Controller::save(const QUrl& url,const QString& json) {
    try {
        auto d=naval::parse_project(json.toUtf8());naval::save_project(url.toLocalFile(),d);
        error_.clear();status_="已保存："+url.toLocalFile();emit statusChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}
bool Controller::exportReport(const QUrl& url,const QString& json) {
    try {
        auto d=naval::parse_project(json.toUtf8());auto report=QJsonDocument::fromJson(naval::serialize_result(d,naval::evaluate(d))).object();
        report["stability"]=QJsonDocument::fromJson(naval::serialize_stability(d)).object();
        report["longitudinal_loads"]=QJsonDocument::fromJson(naval::serialize_loads(d)).object();
        auto bytes=QJsonDocument(report).toJson();
        QSaveFile file(url.toLocalFile());
        if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())throw std::runtime_error("Report could not be saved.");
        error_.clear();status_="计算报告已导出";emit statusChanged();return true;
    } catch(const std::exception& e){fail(e);return false;}
}

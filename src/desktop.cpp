#include "naval/controller.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickItem>
#include <QQuickWindow>
#include <QFont>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTimer>
#include <cmath>
#include <iostream>
QQuickItem* visualChild(QQuickItem* item,const QString& name) {
    if(item->objectName()==name)return item;
    for(auto* child:item->childItems())if(auto* found=visualChild(child,name))return found;
    return nullptr;
}
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    app.setApplicationName("Naval Design");app.setOrganizationName("NavalDesign");
    // Use a real Windows UI font so Chinese labels render instead of tofu boxes,
    // including under the offscreen software backend used by screenshot tests.
    app.setFont(QFont(QStringLiteral("Microsoft YaHei UI"),10));
    QQuickStyle::setStyle("Basic");
    Controller controller;QQmlApplicationEngine engine;
    bool qmlWarnings=false;
    QObject::connect(&engine,&QQmlEngine::warnings,&app,[&](const QList<QQmlError>& warnings){
        qmlWarnings=true;
        for(const auto& warning:warnings)std::cerr<<warning.toString().toStdString()<<'\n';
    });
    engine.rootContext()->setContextProperty("backend",&controller);
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if(engine.rootObjects().isEmpty())return 1;
    if(app.arguments().contains("--smoke-test")) {
        QTimer::singleShot(500,&app,[&]{
            bool ok=controller.error().isEmpty()&&controller.result().contains("draught_m");
            auto* root=engine.rootObjects().front();
            auto* tabs=root->findChild<QObject*>("editorTabs");
            auto* fuel=visualChild(qobject_cast<QQuickWindow*>(root)->contentItem(),"field_fuel_kg");
            auto* calculate=root->findChild<QObject*>("calculateButton");
            ok=ok&&tabs&&fuel&&calculate;
            if(!ok)std::cerr<<"Initial form lookup failed: tabs="<<bool(tabs)<<" fuel="<<bool(fuel)<<" calculate="<<bool(calculate)<<" error="<<controller.error().toStdString()<<'\n';
            if(ok) {
                const double oldMass=controller.result().value("mass_kg").toDouble();
                fuel->forceActiveFocus();fuel->setProperty("text","700000");
                QMetaObject::invokeMethod(fuel,"editingFinished");
                QMetaObject::invokeMethod(calculate,"clicked");
                ok=controller.error().isEmpty()&&std::abs(controller.result().value("mass_kg").toDouble()-oldMass-100000)<1e-8;
                if(!ok)std::cerr<<"Fuel form update failed: old="<<oldMass<<" new="<<controller.result().value("mass_kg").toDouble()<<" error="<<controller.error().toStdString()<<'\n';
                tabs->setProperty("currentIndex",0);
            }
            auto* weights=root->findChild<QQuickItem*>("weightsEditor");
            auto* editor=root->findChild<QObject*>("projectEditor");
            auto* button=root->findChild<QObject*>("calculateButton");
            ok=ok&&weights&&editor&&button;
            if(ok) {
                const double before=controller.result().value("gm_transverse_m").toDouble();
                auto json=QJsonDocument::fromJson(weights->property("text").toString().toUtf8()).object();
                auto list=json["weights"].toArray();auto weight=list[0].toObject();
                weight["z_m"]=weight["z_m"].toDouble()+1;list[0]=weight;json["weights"]=list;
                weights->forceActiveFocus();
                weights->setProperty("text",QString::fromUtf8(QJsonDocument(json).toJson()));
                ok=ok&&root->property("weightsPending").toBool();
                QMetaObject::invokeMethod(button,"clicked");
                ok=ok&&controller.error().isEmpty()&&!root->property("stale").toBool()
                    &&std::abs(before-controller.result().value("gm_transverse_m").toDouble()-weight["mass_kg"].toDouble()/controller.result().value("mass_kg").toDouble())<1e-8;
                if(!ok)std::cerr<<"Weight edit failed: delta="<<before-controller.result().value("gm_transverse_m").toDouble()<<" pending="<<root->property("weightsPending").toBool()<<" error="<<controller.error().toStdString()<<'\n';
                QTemporaryDir dir(QCoreApplication::applicationDirPath()+"/desktop-test-XXXXXX");
                auto url=QUrl::fromLocalFile(dir.path()+"/design.json");
                ok=ok&&dir.isValid()&&controller.save(url,editor->property("text").toString())&&controller.load(url);
                weights->forceActiveFocus();weights->setProperty("text","invalid JSON");
                QMetaObject::invokeMethod(button,"clicked");
                ok=ok&&root->property("stale").toBool()&&root->property("weightsPending").toBool();
            }
            ok=ok&&controller.generateShip(120,16,10,6,0.55,0.9,0.4,0.4,0,5);
            ok=ok&&std::abs(controller.result().value("draught_m").toDouble()-6)<1e-8
                &&std::abs(controller.result().value("mass_kg").toDouble()-6494400)<1e-5;
            {
                // A target KG that makes the remaining hull/equipment CG non-positive must be rejected.
                const double validMass=controller.result().value("mass_kg").toDouble();
                const bool badKgRejected=!controller.generateShip(120,16,10,6,0.55,0.9,0.4,0.4,0,0.1);
                ok=ok&&badKgRejected&&!controller.error().isEmpty()
                    &&std::abs(controller.result().value("mass_kg").toDouble()-validMass)<1e-9;
                if(!badKgRejected)std::cerr<<"Negative CG generator input was accepted\n";
                ok=ok&&controller.generateShip(120,16,10,6,0.55,0.9,0.4,0.4,0,5);
            }
            if(ok) {
                auto design=QJsonDocument::fromJson(controller.projectText().toUtf8()).object();
                auto items=design["weights"].toArray();auto w=items[0].toObject();w["x_m"]=w["x_m"].toDouble()+2;items[0]=w;design["weights"]=items;
                design["openings"]=QJsonArray{QJsonObject{{"name","test sill"},{"x_m",60},{"y_m",8},{"z_m",8}}};
                editor->setProperty("text",QString::fromUtf8(QJsonDocument(design).toJson()));
                QMetaObject::invokeMethod(calculate,"clicked");
                auto trim=controller.result().value("trim").toMap();
                ok=controller.error().isEmpty()&&trim.value("aft_draught_m").toDouble()>trim.value("forward_draught_m").toDouble();
            }
            if(tabs)tabs->setProperty("currentIndex",6);
            // Give the real Canvas paint callback time to run; QML exceptions fail the test.
            QTimer::singleShot(250,&app,[&,ok,root,tabs]{
                bool passed=ok&&!qmlWarnings;
                if(tabs)tabs->setProperty("currentIndex",7);
                auto* stability=visualChild(qobject_cast<QQuickWindow*>(root)->contentItem(),"stabilityButton");
                if(stability)QMetaObject::invokeMethod(stability,"clicked");
                passed=passed&&stability&&controller.error().isEmpty()&&controller.result().value("stability").toMap().value("points").toList().size()==19;
                const auto stabilityReport=controller.result().value("stability").toMap();
                passed=passed&&stabilityReport.value("openings_assessed").toBool()&&!stabilityReport.value("downflooding_angle_deg").isNull();
                // An assessed opening that never floods must show the "no flooding" text, not NaN.
                auto* projectEditorForStability=root->findChild<QObject*>("projectEditor");
                auto* floodingStatus=visualChild(qobject_cast<QQuickWindow*>(root)->contentItem(),"floodingStatus");
                bool labelOk=projectEditorForStability&&floodingStatus;
                if(labelOk) {
                    auto design=QJsonDocument::fromJson(projectEditorForStability->property("text").toString().toUtf8()).object();
                    design["openings"]=QJsonArray{QJsonObject{{"name","port high sill"},{"x_m",60},{"y_m",-8},{"z_m",12}}};
                    projectEditorForStability->setProperty("text",QString::fromUtf8(QJsonDocument(design).toJson()));
                    QMetaObject::invokeMethod(stability,"clicked");
                    auto noAngle=controller.result().value("stability").toMap().value("downflooding_angle_deg");
                    const auto label=floodingStatus->property("text").toString();
                    labelOk=controller.error().isEmpty()&&(!noAngle.isValid()||noAngle.isNull())
                        &&label.contains(QStringLiteral("未检出"))&&!label.contains(QStringLiteral("NaN"));
                    if(!labelOk)std::cerr<<"No-flooding label check failed: label="<<label.toStdString()
                        <<" angleValid="<<noAngle.isValid()<<" error="<<controller.error().toStdString()<<'\n';
                }
                passed=passed&&labelOk;
                QTimer::singleShot(250,&app,[&,passed,root,tabs]{
                    bool success=passed&&!qmlWarnings;
                    if(tabs)tabs->setProperty("currentIndex",8);
                    auto* loads=visualChild(qobject_cast<QQuickWindow*>(root)->contentItem(),"loadsButton");
                    if(loads)QMetaObject::invokeMethod(loads,"clicked");
                    auto report=controller.result().value("longitudinal_loads").toMap();
                    success=success&&loads&&report.value("available").toBool()&&report.value("points").toList().size()>100;
                    // Optional result partitions must coexist at the same revision.
                    success=success&&controller.result().contains("stability");
                    auto* projectEditor=root->findChild<QObject*>("projectEditor");
                    auto* calculate=root->findChild<QObject*>("calculateButton");
                    auto* contentItem=qobject_cast<QQuickWindow*>(root)->contentItem();
                    auto* addArmament=visualChild(contentItem,"add_armament");
                    auto editField=[&](const QString& name,const QString& value) {
                        auto* field=visualChild(contentItem,name);
                        if(!field) {std::cerr<<"Missing form field "<<name.toStdString()<<'\n';return false;}
                        field->forceActiveFocus();field->setProperty("text",value);
                        QMetaObject::invokeMethod(field,"editingFinished");
                        return true;
                    };
                    bool armament=projectEditor&&calculate&&addArmament;
                    if(tabs)tabs->setProperty("currentIndex",4);
                    if(addArmament)QMetaObject::invokeMethod(addArmament,"clicked");
                    if(armament) {
                        // Repeater rebuilds after every edit, so every lookup must be fresh.
                        armament=editField("armament_0_source_note","用户输入：整座重量与每发完整弹药重量")
                            &&editField("armament_0_name","203 mm 双联装炮组")
                            &&editField("armament_0_mount_count","2")
                            &&editField("armament_0_barrels_per_mount","3")
                            &&editField("armament_0_rounds_per_barrel","100")
                            &&editField("armament_0_mount_mass_kg","20000")
                            &&editField("armament_0_round_mass_kg","60")
                            &&editField("armament_0_caliber_mm","203")
                            &&editField("armament_0_x_m","60")
                            &&editField("armament_0_z_m","12")
                            &&editField("armament_0_magazine_x_m","40")
                            &&editField("armament_0_magazine_z_m","3");
                        auto design=QJsonDocument::fromJson(projectEditor->property("text").toString().toUtf8()).object();
                        auto records=design["armament"].toArray();
                        armament=armament&&records.size()==1
                            &&records[0].toObject()["source_note"].toString()==QStringLiteral("用户输入：整座重量与每发完整弹药重量")
                            &&records[0].toObject()["mount_count"].toInt()==2
                            &&records[0].toObject()["mount_mass_kg"].toDouble()==20000;
                        QMetaObject::invokeMethod(calculate,"clicked");
                        armament=armament&&controller.error().isEmpty()
                            &&std::abs(controller.result().value("armament_mass_kg").toDouble()-40000)<1e-9
                            &&std::abs(controller.result().value("ammunition_mass_kg").toDouble()-36000)<1e-9
                            &&std::abs(controller.result().value("gun_barrels").toDouble()-6)<1e-9
                            &&std::abs(controller.result().value("mass_kg").toDouble()-6570400)<1e-5;
                        QTemporaryDir dir(QCoreApplication::applicationDirPath()+"/desktop-armament-XXXXXX");
                        auto url=QUrl::fromLocalFile(dir.path()+"/armament-design.json");
                        armament=armament&&dir.isValid()
                            &&controller.save(url,projectEditor->property("text").toString())&&controller.load(url);
                        auto reloaded=QJsonDocument::fromJson(controller.projectText().toUtf8()).object();
                        armament=armament&&reloaded["armament"].toArray().size()==1
                            &&std::abs(controller.result().value("armament_mass_kg").toDouble()-40000)<1e-9;
                        if(tabs)tabs->setProperty("currentIndex",6);
                        if(!armament)std::cerr<<"Armament form integration failed: error="<<controller.error().toStdString()<<'\n';
                    }
                    success=success&&armament;
                    QTimer::singleShot(250,&app,[&,success,root,tabs]{
                        bool complete=success&&!qmlWarnings;
                        auto* projectEditor=root->findChild<QObject*>("projectEditor");
                        auto* calculate=root->findChild<QObject*>("calculateButton");
                        auto* removeArmament=visualChild(qobject_cast<QQuickWindow*>(root)->contentItem(),"delete_armament_0");
                        bool removed=projectEditor&&calculate&&removeArmament;
                        if(removeArmament)QMetaObject::invokeMethod(removeArmament,"clicked");
                        if(removed)QMetaObject::invokeMethod(calculate,"clicked");
                        auto design=QJsonDocument::fromJson(projectEditor?projectEditor->property("text").toString().toUtf8():QByteArray()).object();
                        removed=removed&&controller.error().isEmpty()
                            &&design["armament"].toArray().isEmpty()
                            &&std::abs(controller.result().value("armament_mass_kg").toDouble())<1e-9
                            &&std::abs(controller.result().value("mass_kg").toDouble()-6494400)<1e-5;
                        complete=complete&&removed&&controller.property("revision").toInt()>0;
                        if(!removed)std::cerr<<"Armament delete check failed: button="<<bool(removeArmament)
                            <<" editor="<<bool(projectEditor)<<" calculate="<<bool(calculate)
                            <<" armament_count="<<design["armament"].toArray().size()
                            <<" armament_mass="<<controller.result().value("armament_mass_kg").toDouble()
                            <<" mass="<<controller.result().value("mass_kg").toDouble()
                            <<" error="<<controller.error().toStdString()<<'\n';
                        // A failed calculation must keep the previous result snapshot.
                        if(projectEditor&&calculate) {
                            projectEditor->setProperty("text","{ broken project");
                            QMetaObject::invokeMethod(calculate,"clicked");
                            const bool kept=!controller.error().isEmpty()
                                &&std::abs(controller.result().value("mass_kg").toDouble()-6494400)<1e-5;
                            if(!kept)std::cerr<<"Error boundary check failed: error="<<controller.error().toStdString()
                                <<" mass="<<controller.result().value("mass_kg").toDouble()<<'\n';
                            complete=complete&&kept;
                        }
                        std::cout<<(complete?"PASS QML forms, project I/O, trim, GZ, longitudinal loads, armament, delete, error boundary and Canvas runtime\n":"FAIL desktop integration\n");
                        app.exit(complete?0:1);
                    });
                });
            });
        });
    }
    if(app.arguments().contains("--screenshot")) {
        int screenshotTab=3;
        for(const auto& argument:app.arguments())
            if(argument.startsWith("--screenshot-tab="))screenshotTab=argument.mid(17).toInt();
        QTimer::singleShot(900,&app,[&,screenshotTab]{
            auto* root=qobject_cast<QQuickWindow*>(engine.rootObjects().front());
            if(auto* tabs=root->findChild<QObject*>("editorTabs"))tabs->setProperty("currentIndex",screenshotTab);
            QTimer::singleShot(500,&app,[&,root]{
                const auto image=root->grabWindow();
                image.save(QCoreApplication::applicationDirPath()+"/ui-preview.png");
                app.quit();
            });
        });
    }
    return app.exec();
}

#include "naval/controller.hpp"
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
QQuickItem* find(QQuickItem* item,const QString& name) {
    if(item->objectName()==name)return item;
    for(auto* child:item->childItems())if(auto* found=find(child,name))return found;
    return nullptr;
}
}
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);QQuickStyle::setStyle("Basic");
    Controller controller;QQmlApplicationEngine engine;
    bool warnings=false;
    QObject::connect(&engine,&QQmlEngine::warnings,&app,[&](const QList<QQmlError>&){warnings=true;});
    engine.rootContext()->setContextProperty("backend",&controller);
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if(engine.rootObjects().isEmpty())return 1;
    QTimer::singleShot(500,&app,[&]{
        int failures=0;
        auto* root=qobject_cast<QQuickWindow*>(engine.rootObjects().front());
        auto field=[&](const QString& name) {
            auto* item=find(root->contentItem(),name);
            require(item!=nullptr,"Missing QML field");return item;
        };
        auto row=[&](const QString& group,int index,const QString& key,const QString& text,bool numeric) {
            require(QMetaObject::invokeMethod(root,"editRow",Q_ARG(QVariant,group),Q_ARG(QVariant,index),
                Q_ARG(QVariant,key),Q_ARG(QVariant,text),Q_ARG(QVariant,numeric)),"Could not invoke row edit");
        };
        auto edit=[&](const QString& name,const QString& value) {
            auto* item=field(name);item->forceActiveFocus();item->setProperty("text",value);
            QMetaObject::invokeMethod(item,"textEdited");
            QMetaObject::invokeMethod(item,"editingFinished");
        };
        auto test=[&](const char* name,auto fn) {
            try {
                require(controller.generateShip(120,16,10,6,0.55,0.9,0.4,0.4,0,5),"Reset failed");
                field("editorTabs")->setProperty("currentIndex",4);
                fn();std::cout<<"PASS "<<name<<'\n';
            }catch(const std::exception& e){++failures;std::cerr<<"FAIL "<<name<<": "<<e.what()<<'\n';}
        };
        test("invalid draft survives sibling edits and blocks calculation",[&]{
            row("armament",0,"add","",false);
            edit("armament_0_mount_count","bad count");
            edit("armament_0_name","renamed group");
            require(field("armament_0_mount_count")->property("text").toString()=="bad count","Invalid input was silently replaced with its previous value");
            const int revision=controller.revision();
            QMetaObject::invokeMethod(field("calculateButton"),"clicked");
            require(controller.revision()==revision&&root->property("stale").toBool(),"Invalid draft did not block calculation");
            edit("armament_0_mount_count","2");
            QMetaObject::invokeMethod(field("calculateButton"),"clicked");
            require(controller.error().isEmpty()&&!root->property("stale").toBool(),"Corrected draft did not recover");
        });
        test("adding and deleting other rows preserve errors and remap drafts",[&]{
            row("armament",0,"add","",false);row("armament",0,"add","",false);
            edit("armament_1_mount_count","bad count");
            row("armament",0,"add","",false);
            row("armament",0,"remove","",false);
            const int revision=controller.revision();
            QMetaObject::invokeMethod(field("calculateButton"),"clicked");
            require(controller.revision()==revision&&root->property("stale").toBool(),"Row mutation cleared an unrelated validation error");
            require(field("armament_0_mount_count")->property("text").toString()=="bad count","Invalid draft did not follow its shifted row");
            row("armament",0,"remove","",false);
            QMetaObject::invokeMethod(field("calculateButton"),"clicked");
            require(controller.error().isEmpty()&&!root->property("stale").toBool(),"Deleting the invalid row did not clear its error");
        });
        test("typing marks project dirty before the field loses focus",[&]{
            root->setProperty("dirty",false);root->setProperty("stale",false);
            auto* item=field("weights_0_mass_kg");item->forceActiveFocus();item->setProperty("text","5000000");
            QMetaObject::invokeMethod(item,"textEdited");
            require(root->property("dirty").toBool()&&root->property("stale").toBool(),"Focused edit can be closed without a discard prompt");
            QMetaObject::invokeMethod(item,"editingFinished");
        });
        test("same project recompute preserves optional results; changed project invalidates",[&]{
            auto d=naval::example_design();d.resistance.enabled=false;d.propulsion.enabled=false;
            const auto json=QString::fromUtf8(naval::serialize_project(d));
            require(controller.calculateStability(json)&&controller.calculateLoads(json),"Optional calculations failed");
            const auto before=controller.result();const int revision=controller.revision();
            require(controller.calculate(json),"Base calculation failed");
            require(controller.result()==before&&controller.revision()==revision,"Same input cleared optional results or changed revision");
            d.weights[0].z_m+=0.1;
            require(controller.calculate(QString::fromUtf8(naval::serialize_project(d))),"Changed project failed");
            require(!controller.result().contains("stability")&&!controller.result().contains("longitudinal_loads")&&controller.revision()==revision+1,"Changed input retained stale partitions");
        });
        test("focused draft commits before calculate",[&]{
            auto* mass=field("weights_0_mass_kg");
            mass->forceActiveFocus();mass->setProperty("text","5000000");
            QMetaObject::invokeMethod(mass,"textEdited");
            QMetaObject::invokeMethod(field("calculateButton"),"clicked");
            require(controller.error().isEmpty(),"calculate failed after focused draft");
            require(std::abs(controller.result().value("mass_kg").toDouble()-6500000)<1e-5,
                "focused draft was not committed before calculate");
        });
        if(warnings){++failures;std::cerr<<"FAIL QML warnings\n";}
        app.exit(failures?1:0);
    });
    return app.exec();
}

#include "naval/project.hpp"
#include <QCoreApplication>
#include <iostream>
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv); auto args=app.arguments();
    try {
        if(args.size()==3 && args[1]=="example") {
            naval::save_project(args[2],naval::example_design());
            std::cout<<"Project saved. This is an analytical hull example, not a historical warship.\n";
        } else if(args.size()==3 && args[1]=="evaluate") {
            auto d=naval::load_project(args[2]);
            std::cout<<naval::serialize_result(d,naval::evaluate(d)).constData();
        } else if(args.size()==3 && args[1]=="stability") {
            std::cout<<naval::serialize_stability(naval::load_project(args[2])).constData();
        } else if(args.size()==3 && args[1]=="loads") {
            std::cout<<naval::serialize_loads(naval::load_project(args[2])).constData();
        } else {
            std::cerr<<"Naval Design 0.4\nUsage:\n  naval_cli example <project.json>\n  naval_cli evaluate <project.json>\n  naval_cli stability <project.json>\n  naval_cli loads <project.json>\n";
            return 2;
        }
        return 0;
    } catch(const std::exception& e) { std::cerr<<"Error: "<<e.what()<<'\n'; return 1; }
}

#pragma once
#include "naval/core.hpp"
#include <QByteArray>
#include <QString>
namespace naval {
Design parse_project(const QByteArray& json);
QByteArray serialize_project(const Design& design);
Design load_project(const QString& path);
void save_project(const QString& path, const Design& design);
QByteArray serialize_result(const Design& design, const Result& result);
QByteArray serialize_stability(const Design& design);
QByteArray serialize_loads(const Design& design);
}

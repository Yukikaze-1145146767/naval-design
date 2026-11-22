#pragma once
#include "naval/project.hpp"
#include <QObject>
#include <QVariantMap>
#include <QUrl>
class Controller : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString projectText READ projectText NOTIFY projectChanged)
    Q_PROPERTY(QVariantMap result READ result NOTIFY resultChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(int revision READ revision NOTIFY resultChanged)
public:
    explicit Controller(QObject* parent=nullptr);
    QString projectText() const {return text_;}
    QVariantMap result() const {return result_;}
    QString error() const {return error_;}
    QString status() const {return status_;}
    int revision() const {return revision_;}
    Q_INVOKABLE bool calculate(const QString& json);
    Q_INVOKABLE bool calculateStability(const QString& json);
    Q_INVOKABLE bool calculateLoads(const QString& json);
    Q_INVOKABLE bool generate(double length,double beam,double depth,double massTonnes,double kg);
    Q_INVOKABLE bool generateShip(double length,double beam,double depth,double draught,double cb,double cm,double entrance,double run,double transom,double kg);
    Q_INVOKABLE bool load(const QUrl& url);
    Q_INVOKABLE bool save(const QUrl& url,const QString& json);
    Q_INVOKABLE bool exportReport(const QUrl& url,const QString& json);
signals:
    void projectChanged();
    void resultChanged();
    void statusChanged();
private:
    bool refreshBase(const QString& json);
    void fail(const std::exception& e);
    QString text_,error_,status_,last_json_;
    QVariantMap result_,base_result_;
    int revision_=0;
};

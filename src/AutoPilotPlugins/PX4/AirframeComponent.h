#pragma once

#include "VehicleComponent.h"

class AirframeComponent : public VehicleComponent
{
    Q_OBJECT

public:
    AirframeComponent(Vehicle* vehicles, AutoPilotPlugin* autopilot, QObject* parent = nullptr);

    // Virtuals from VehicleComponent
    virtual QStringList setupCompleteChangedTriggerList(void) const;

    // Virtuals from VehicleComponent
    virtual QString name(void) const;
    virtual QString description(void) const;
    virtual QString iconResource(void) const;
    virtual bool requiresSetup(void) const;
    virtual bool setupComplete(void) const;
    virtual QUrl setupSource(void) const;
    virtual QUrl summaryQmlSource(void) const;

private:
    const QString   _name;
    QVariantList     _summaryItems;
};

// K9 reports MAV_AUTOPILOT_PX4 but has its own airframe parameter and no PX4 presets.
class ACFlyAirframeComponent final : public AirframeComponent
{
    Q_OBJECT
    Q_PROPERTY(QString frameDescription READ frameDescription NOTIFY frameDescriptionChanged)

public:
    ACFlyAirframeComponent(Vehicle* vehicle, AutoPilotPlugin* autopilot, QObject* parent);
    static bool matches(Vehicle* vehicle);
    QString name() const override { return tr("ACFly 机架"); }
    QString description() const override { return tr("查看飞控报告的机架型号"); }
    QStringList setupCompleteChangedTriggerList() const override { return {QStringLiteral("AC_UAVType")}; }
    bool requiresSetup() const override { return false; }
    bool setupComplete() const override;
    QUrl setupSource() const override;
    QUrl summaryQmlSource() const override { return setupSource(); }
    QString frameDescription() const;

signals:
    void frameDescriptionChanged();

private:
    int _frameType() const;
};

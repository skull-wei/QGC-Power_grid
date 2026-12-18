#include "AirframeComponent.h"
#include "Fact.h"
#include "ParameterManager.h"
#include "Vehicle.h"

AirframeComponent::AirframeComponent(Vehicle* vehicle, AutoPilotPlugin* autopilot, QObject* parent)
    : VehicleComponent(vehicle, autopilot, AutoPilotPlugin::UnknownVehicleComponent, parent)
    , _name(tr("Airframe"))
{

}

QString AirframeComponent::name(void) const
{
    return _name;
}

QString AirframeComponent::description(void) const
{
    return tr("Configure the airframe type and apply default tuning parameters.");
}

QString AirframeComponent::iconResource(void) const
{
    return "/qmlimages/AirframeComponentIcon.png";
}

bool AirframeComponent::requiresSetup(void) const
{
    return true;
}

bool AirframeComponent::setupComplete(void) const
{
    return _vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, QStringLiteral("SYS_AUTOSTART"))->rawValue().toInt() != 0;
}

QStringList AirframeComponent::setupCompleteChangedTriggerList(void) const
{
    return QStringList(QStringLiteral("SYS_AUTOSTART"));
}

QUrl AirframeComponent::setupSource(void) const
{
    return QUrl::fromUserInput("qrc:/qml/QGroundControl/AutoPilotPlugins/PX4/AirframeComponent.qml");
}

QUrl AirframeComponent::summaryQmlSource(void) const
{
    return QUrl::fromUserInput("qrc:/qml/QGroundControl/AutoPilotPlugins/PX4/AirframeComponentSummary.qml");
}

ACFlyAirframeComponent::ACFlyAirframeComponent(Vehicle* vehicle, AutoPilotPlugin* autopilot, QObject* parent)
    : AirframeComponent(vehicle, autopilot, parent)
{
    connect(this, &VehicleComponent::setupCompleteChanged, this, &ACFlyAirframeComponent::frameDescriptionChanged);
}

bool ACFlyAirframeComponent::matches(Vehicle* vehicle)
{
    auto* pm = vehicle ? vehicle->parameterManager() : nullptr;
    constexpr int component = ParameterManager::defaultComponentId;
    return pm && pm->parametersReady()
           && pm->parameterExists(component, QStringLiteral("AC_UAVType"))
           && pm->parameterExists(component, QStringLiteral("Lk_CommuCfg"))
           && !pm->parameterExists(component, QStringLiteral("SYS_AUTOSTART"))
           && !pm->parameterExists(component, QStringLiteral("SYS_AUTOCONFIG"));
}

int ACFlyAirframeComponent::_frameType() const
{
    auto* pm = _vehicle ? _vehicle->parameterManager() : nullptr;
    const QString key = QStringLiteral("AC_UAVType");
    if (!pm || !pm->parametersReady() || pm->missingParameters()
        || !pm->parameterExists(ParameterManager::defaultComponentId, key)) {
        return -1;
    }
    bool valid = false;
    const int type = pm->getParameter(ParameterManager::defaultComponentId, key)->rawValue().toInt(&valid);
    return valid ? type : -1;
}

// K9 ControlSystem.hpp UAVType values. These are display labels, never PX4 autostart IDs.
static QString acflyFrameName(int type)
{
    switch (type) {
    case 10: return ACFlyAirframeComponent::tr("四旋翼 X 型");
    case 11: return ACFlyAirframeComponent::tr("六旋翼 X 型");
    case 12: return ACFlyAirframeComponent::tr("八旋翼 X 型");
    case 15: return ACFlyAirframeComponent::tr("四旋翼十字型");
    case 16: return ACFlyAirframeComponent::tr("六旋翼十字型");
    case 17: return ACFlyAirframeComponent::tr("八旋翼十字型");
    case 20: return ACFlyAirframeComponent::tr("四旋翼双 X 型");
    case 21: return ACFlyAirframeComponent::tr("六旋翼双 X 型");
    case 22: return ACFlyAirframeComponent::tr("八旋翼双 X 型");
    case 31: return ACFlyAirframeComponent::tr("六旋翼双十字型");
    case 41: return ACFlyAirframeComponent::tr("六旋翼 H 型");
    case 51: return ACFlyAirframeComponent::tr("六旋翼双 H 型");
    case 52: return ACFlyAirframeComponent::tr("八旋翼双 X 型 2");
    case 71: return ACFlyAirframeComponent::tr("六旋翼横向双 H 型");
    case 80: return ACFlyAirframeComponent::tr("三旋翼（后尾舵）");
    case 100: return ACFlyAirframeComponent::tr("直升机（单主旋翼）");
    case 160: return ACFlyAirframeComponent::tr("共轴双桨双舵机");
    case 161: return ACFlyAirframeComponent::tr("共轴双桨三舵机");
    default: return {};
    }
}

bool ACFlyAirframeComponent::setupComplete() const
{
    return !acflyFrameName(_frameType()).isEmpty();
}

QString ACFlyAirframeComponent::frameDescription() const
{
    const int type = _frameType();
    if (type < 0) {
        return tr("机架参数不完整，请重新读取参数");
    }
    const QString label = acflyFrameName(type);
    return tr("%1  ·  AC_UAVType = %2").arg(label.isEmpty() ? tr("未知机架") : label).arg(type);
}

QUrl ACFlyAirframeComponent::setupSource() const
{
    return QUrl(QStringLiteral("qrc:/qml/QGroundControl/AutoPilotPlugins/PX4/ACFlyAirframe.qml"));
}

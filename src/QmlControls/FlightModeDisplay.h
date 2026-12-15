#pragma once

#include <QtCore/QCoreApplication>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QTranslator>

// Presentation only: preserve the firmware's mode string for all control operations.
namespace FlightModeDisplay {
inline QString bilingual(const QString& mode, const QObject* firmwarePlugin)
{
    if (mode.isEmpty() || !firmwarePlugin) {
        return mode;
    }
    static QTranslator chinese;
    static const bool loaded = chinese.load(QStringLiteral(":/i18n/qgc_source_zh_CN.qm"));
    if (!loaded) {
        return mode;
    }

    struct Entry
    {
        const char* context;
        const char* english;
    };

    // Canonical names from the firmware plugins. New/unknown firmware modes retain their original text.
    static constexpr Entry entries[] = {
        {"PX4FirmwarePlugin", "Manual"},
        {"PX4FirmwarePlugin", "Acro"},
        {"PX4FirmwarePlugin", "Stabilized"},
        {"PX4FirmwarePlugin", "Rattitude"},
        {"PX4FirmwarePlugin", "Altitude"},
        {"PX4FirmwarePlugin", "Position"},
        {"PX4FirmwarePlugin", "Offboard"},
        {"PX4FirmwarePlugin", "Ready"},
        {"PX4FirmwarePlugin", "Takeoff"},
        {"PX4FirmwarePlugin", "Hold"},
        {"PX4FirmwarePlugin", "Mission"},
        {"PX4FirmwarePlugin", "Return"},
        {"PX4FirmwarePlugin", "Land"},
        {"PX4FirmwarePlugin", "Precision Land"},
        {"PX4FirmwarePlugin", "Follow Me"},
        {"PX4FirmwarePlugin", "Simple"},
        {"PX4FirmwarePlugin", "Orbit"},
        {"PX4FirmwarePlugin", "Position Slow"},
        {"PX4FirmwarePlugin", "Altitude Cruise"},
        {"PX4FirmwarePlugin", "Termination"},
        {"PX4FirmwarePlugin", "VTOL Takeoff"},
        {"PX4FirmwarePlugin", "Guided Course"},
        {"APMFirmwarePlugin", "Guided"},
        {"APMFirmwarePlugin", "RTL"},
        {"APMFirmwarePlugin", "Smart RTL"},
        {"APMFirmwarePlugin", "Auto"},
        {"ArduCopterFirmwarePlugin", "Stabilize"},
        {"ArduCopterFirmwarePlugin", "Acro"},
        {"ArduCopterFirmwarePlugin", "Altitude Hold"},
        {"ArduCopterFirmwarePlugin", "Auto"},
        {"ArduCopterFirmwarePlugin", "Guided"},
        {"ArduCopterFirmwarePlugin", "Loiter"},
        {"ArduCopterFirmwarePlugin", "RTL"},
        {"ArduCopterFirmwarePlugin", "Circle"},
        {"ArduCopterFirmwarePlugin", "Land"},
        {"ArduCopterFirmwarePlugin", "Drift"},
        {"ArduCopterFirmwarePlugin", "Sport"},
        {"ArduCopterFirmwarePlugin", "Flip"},
        {"ArduCopterFirmwarePlugin", "Autotune"},
        {"ArduCopterFirmwarePlugin", "Position Hold"},
        {"ArduCopterFirmwarePlugin", "Brake"},
        {"ArduCopterFirmwarePlugin", "Throw"},
        {"ArduCopterFirmwarePlugin", "Avoid ADSB"},
        {"ArduCopterFirmwarePlugin", "Guided No GPS"},
        {"ArduCopterFirmwarePlugin", "Smart RTL"},
        {"ArduCopterFirmwarePlugin", "Flow Hold"},
        {"ArduCopterFirmwarePlugin", "Follow"},
        {"ArduCopterFirmwarePlugin", "ZigZag"},
        {"ArduCopterFirmwarePlugin", "SystemID"},
        {"ArduCopterFirmwarePlugin", "AutoRotate"},
        {"ArduCopterFirmwarePlugin", "AutoRTL"},
        {"ArduCopterFirmwarePlugin", "Turtle"},
        {"ArduPlaneFirmwarePlugin", "Manual"},
        {"ArduPlaneFirmwarePlugin", "Circle"},
        {"ArduPlaneFirmwarePlugin", "Stabilize"},
        {"ArduPlaneFirmwarePlugin", "Training"},
        {"ArduPlaneFirmwarePlugin", "Acro"},
        {"ArduPlaneFirmwarePlugin", "FBW A"},
        {"ArduPlaneFirmwarePlugin", "FBW B"},
        {"ArduPlaneFirmwarePlugin", "Cruise"},
        {"ArduPlaneFirmwarePlugin", "Autotune"},
        {"ArduPlaneFirmwarePlugin", "Auto"},
        {"ArduPlaneFirmwarePlugin", "RTL"},
        {"ArduPlaneFirmwarePlugin", "Loiter"},
        {"ArduPlaneFirmwarePlugin", "Takeoff"},
        {"ArduPlaneFirmwarePlugin", "Avoid ADSB"},
        {"ArduPlaneFirmwarePlugin", "Guided"},
        {"ArduPlaneFirmwarePlugin", "Initializing"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane Stabilize"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane Hover"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane Loiter"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane Land"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane RTL"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane AutoTune"},
        {"ArduPlaneFirmwarePlugin", "QuadPlane Acro"},
        {"ArduPlaneFirmwarePlugin", "Thermal"},
        {"ArduPlaneFirmwarePlugin", "Loiter to QLand"},
        {"ArduPlaneFirmwarePlugin", "Autoland"},
        {"ArduRoverFirmwarePlugin", "Manual"},
        {"ArduRoverFirmwarePlugin", "Acro"},
        {"ArduRoverFirmwarePlugin", "Learning"},
        {"ArduRoverFirmwarePlugin", "Steering"},
        {"ArduRoverFirmwarePlugin", "Hold"},
        {"ArduRoverFirmwarePlugin", "Loiter"},
        {"ArduRoverFirmwarePlugin", "Follow"},
        {"ArduRoverFirmwarePlugin", "Simple"},
        {"ArduRoverFirmwarePlugin", "Dock"},
        {"ArduRoverFirmwarePlugin", "Circle"},
        {"ArduRoverFirmwarePlugin", "Auto"},
        {"ArduRoverFirmwarePlugin", "RTL"},
        {"ArduRoverFirmwarePlugin", "Smart RTL"},
        {"ArduRoverFirmwarePlugin", "Guided"},
        {"ArduRoverFirmwarePlugin", "Initializing"},
        {"ArduSubFirmwarePlugin", "Manual"},
        {"ArduSubFirmwarePlugin", "Stabilize"},
        {"ArduSubFirmwarePlugin", "Acro"},
        {"ArduSubFirmwarePlugin", "Depth Hold"},
        {"ArduSubFirmwarePlugin", "Auto"},
        {"ArduSubFirmwarePlugin", "Guided"},
        {"ArduSubFirmwarePlugin", "Circle"},
        {"ArduSubFirmwarePlugin", "Surface"},
        {"ArduSubFirmwarePlugin", "Position Hold"},
        {"ArduSubFirmwarePlugin", "Motor Detection"},
        {"ArduSubFirmwarePlugin", "Surftrak"},
    };
    for (const auto& entry : entries) {
        if (!firmwarePlugin->inherits(entry.context)) {
            continue;
        }
        const QString english = QString::fromUtf8(entry.english);
        const QString localized = QCoreApplication::translate(entry.context, entry.english);
        QString chineseName = chinese.translate(entry.context, entry.english);
        if (chineseName == english && english == QStringLiteral("FBW A"))
            chineseName = QStringLiteral("电传 A");
        if (chineseName == english && english == QStringLiteral("FBW B"))
            chineseName = QStringLiteral("电传 B");
        if (mode != localized && mode.compare(english, Qt::CaseInsensitive) != 0 && mode != chineseName) {
            continue;
        }
        if (chineseName.isEmpty() || chineseName == english) {
            return mode;
        }
        return chineseName + QStringLiteral("（") + english + QStringLiteral("）");
    }
    return mode;
}
}  // namespace FlightModeDisplay

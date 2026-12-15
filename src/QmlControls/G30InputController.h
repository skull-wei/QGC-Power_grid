#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QVariantMap>
#include <QtQmlIntegration/QtQmlIntegration>

#include "G30ControlSession.h"
#include "G30MechanismSimulation.h"
#include "G30SwitchEdge.h"

class Vehicle;

class G30InputController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantMap mechanismState READ mechanismState NOTIFY mechanismChanged)
    Q_PROPERTY(
        int flightInputProtocol READ flightInputProtocol WRITE setFlightInputProtocol NOTIFY flightInputProtocolChanged)
    Q_PROPERTY(QVariantMap snapshot READ snapshot NOTIFY snapshotChanged)
    Q_PROPERTY(bool flightEnabled READ flightEnabled NOTIFY flightChanged)
    Q_PROPERTY(QString flightStatus READ flightStatus NOTIFY flightChanged)
    Q_PROPERTY(QVariantMap controlState READ controlState NOTIFY controlStateChanged)
    Q_PROPERTY(QString switchStatus READ switchStatus NOTIFY flightChanged)
    Q_PROPERTY(quint64 sentSamples READ sentSamples NOTIFY flightChanged)
public:
    explicit G30InputController(QObject* parent = nullptr);

    QVariantMap snapshot() const { return _snapshot; }

    bool flightEnabled() const { return _flightEnabled; }

    QString flightStatus() const { return _flightStatus; }

    QString switchStatus() const { return _controlSession.status(); }

    QVariantMap controlState() const { return _controlState; }

    quint64 sentSamples() const { return _sentSamples; }

    int flightInputProtocol() const;
    void setFlightInputProtocol(int protocol);
    Q_INVOKABLE void setEnabled(bool enabled);
    Q_INVOKABLE void captureReference();
    Q_INVOKABLE QString flightModeDisplayText(const QString& mode, Vehicle* vehicle) const;

    QVariantMap mechanismState() const { return _mechanismState; }

    Q_INVOKABLE void setMechanismEnabled(bool enabled);
    Q_INVOKABLE void setMechanismScenario(bool bearing, bool liftOff);
    Q_INVOKABLE void setMechanismTimeout(bool enabled);
    Q_INVOKABLE void injectMechanismFault();
    Q_INVOKABLE void resetMechanismFault();
    Q_INVOKABLE void setFlightEnabled(bool enabled);
signals:
    void flightInputProtocolChanged();
    void snapshotChanged();
    void flightChanged();
    void controlStateChanged();
    void mechanismChanged();

private:
    void updateSnapshot();
    void refreshControlState();
    void refreshMechanism();
    void updateFlight();
    void updateSwitches(Vehicle* vehicle, const QVariantList& channels);
    QString flightBlockReason() const;
    void stopFlight(const QString& reason);
    QTimer _timer;
    QVariantMap _snapshot;
    QVariantMap _controlState;
    QVariantMap _mechanismState;
    G30MechanismSimulation _mechanism;
    QString _lastJson;
    QElapsedTimer _snapshotAge;
    QPointer<Vehicle> _flightVehicle;
    bool _flightEnabled = false;
    QString _flightStatus;
    quint64 _sentSamples = 0;
    qint64 _lastSentSample = -1;
    int _flightSession = -1;
    G30EnableModeSync _enableModeSync;
    G30SwitchEdge _armSwitch;
    G30SwitchEdge _modeSwitch;
    G30SwitchEdge _displayModeSwitch;
    qint64 _displaySample = -1;
    int _displaySession = -1;
    G30ControlSession _controlSession;
    QElapsedTimer _switchClock;
};

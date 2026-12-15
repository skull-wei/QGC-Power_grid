#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QVariantMap>

#include "G30CommandState.h"
#include "QGCMAVLink.h"

class Vehicle;

class G30ControlSession : public QObject
{
    Q_OBJECT
public:
    explicit G30ControlSession(QObject* parent = nullptr);
    void setVehicle(Vehicle* vehicle);
    void setAuthorized(bool authorized);
    void tick(int physicalMode, bool modeSettled);
    void requestMode(int position);
    void requestArmed(bool arm, bool axesCentered, bool throttleReady);
    bool manualAllowed() const;
    QVariantMap snapshot() const;

    QString status() const { return _status; }

signals:
    void changed();

private:
    bool fresh() const;
    bool offboard() const;
    QString modeName(int position) const;
    void dispatchMode(int position);
    void requestPromptFeedback();
    void observeMessage(const mavlink_message_t& message);
    void clearQueuedMode();
    void setStatus(const QString& text);
    QPointer<Vehicle> _vehicle;
    QElapsedTimer _clock;
    qint64 _heartbeatAt = -1;
    G30ModeIntent _queued;
    bool _authorized = false;
    QString _requestedMode;
    qint64 _dispatchedAt = -1;
    qint64 _lastFeedbackMs = -1;
    quint64 _requestGeneration = 0;
    bool _requestedArmed = false;
    QString _status;
    G30CommandState _command;
};

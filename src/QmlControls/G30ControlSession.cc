#include "G30ControlSession.h"

#include <QtCore/QTimer>

#include "FirmwarePlugin.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

QGC_LOGGING_CATEGORY(G30ControlSessionLog, "qgc.g30.control")

G30ControlSession::G30ControlSession(QObject* parent) : QObject(parent)
{
    _clock.start();
    _status = tr("操纵未启用");
}

void G30ControlSession::setStatus(const QString& text)
{
    if (_status != text) {
        _status = text;
        qCInfo(G30ControlSessionLog) << text;
        emit changed();
    }
}

void G30ControlSession::clearQueuedMode()
{
    _queued.clear();
}

void G30ControlSession::setVehicle(Vehicle* vehicle)
{
    if (_vehicle == vehicle)
        return;
    if (_vehicle)
        disconnect(_vehicle, nullptr, this, nullptr);
    _command = {};
    ++_requestGeneration;
    _lastFeedbackMs = -1;
    clearQueuedMode();
    _authorized = false;
    _heartbeatAt = -1;
    _vehicle = vehicle;
    _requestedMode.clear();
    if (vehicle) {
        connect(vehicle, &Vehicle::mavlinkMessageReceived, this, &G30ControlSession::observeMessage);
        connect(
            vehicle, &Vehicle::mavCommandResult, this,
            [this](int vehicleId, int component, int command, int ackResult, int failureCode) {
                if (!_vehicle || vehicleId != _vehicle->id() || component != _vehicle->defaultComponentId() ||
                    !_command.pending())
                    return;
                const int expected =
                    _command.kind() == G30CommandState::Kind::Mode ? MAV_CMD_DO_SET_MODE : MAV_CMD_COMPONENT_ARM_DISARM;
                if (command != expected || (ackResult == MAV_RESULT_ACCEPTED && failureCode == 0) ||
                    ackResult == MAV_RESULT_IN_PROGRESS)
                    return;
                _command.reject();
                clearQueuedMode();
                setStatus(tr("命令被拒绝或发送失败（结果 %1，原因 %2）；需重新拨动").arg(ackResult).arg(failureCode));
            });
        connect(vehicle, &QObject::destroyed, this, [this]() {
            _command.cancel();
            clearQueuedMode();
            _authorized = false;
            _heartbeatAt = -1;
            setStatus(tr("目标飞机已移除，操纵已退出"));
        });
    }
    setStatus(tr("目标已更新，等待新的飞控心跳并重新启用"));
    emit changed();
}

bool G30ControlSession::fresh() const
{
    return _vehicle && _vehicle == MultiVehicleManager::instance()->activeVehicle() && _heartbeatAt >= 0 &&
           _clock.elapsed() - _heartbeatAt < 3000 && !_vehicle->vehicleLinkManager()->communicationLost();
}

bool G30ControlSession::offboard() const
{
    if (!_vehicle)
        return false;
    const QString mode = _vehicle->firmwarePlugin()->offboardFlightMode();
    return !mode.isEmpty() && _vehicle->flightMode() == mode;
}

bool G30ControlSession::manualAllowed() const
{
    return _authorized && fresh() && !offboard();
}

void G30ControlSession::setAuthorized(bool authorized)
{
    _command.cancel();
    ++_requestGeneration;
    clearQueuedMode();
    _authorized = authorized;
    setStatus(authorized ? tr("操纵已启用；未解锁时同步右拨杆，已解锁恢复保持原模式")
                         : tr("操纵已退出，拨杆命令权限已撤销"));
    emit changed();
}

QString G30ControlSession::modeName(int position) const
{
    if (!_vehicle)
        return {};
    auto* plugin = _vehicle->firmwarePlugin();
    if (position == 0)
        return plugin->stabilizedFlightMode();
    if (position == 1)
        return plugin->offboardFlightMode();
    if (position == 2)
        return plugin->positionFlightMode();
    return {};
}

void G30ControlSession::requestMode(int position)
{
    // Every new stable destination supersedes an unsent destination, including rejected Offboard.
    clearQueuedMode();
    if (!_authorized || !fresh()) {
        setStatus(tr("切模未发送：操纵未启用或目标心跳失效"));
        return;
    }
    if (position == 1) {
        setStatus(tr("Offboard 外部控制未就绪：本阶段未接入就绪反馈，未发送切模请求"));
        return;
    }
    if (modeName(position).isEmpty()) {
        setStatus(tr("切模未发送：当前固件没有该模式映射"));
        return;
    }
    if (offboard() && _vehicle->armed()) {
        setStatus(tr("空中 Offboard 接管尚未开放，请使用已验证的接管流程"));
        return;
    }
    if (_command.pending()) {
        _queued.replace(position, _clock.elapsed());
        setStatus(tr("等待当前事务；最新模式意图：%1").arg(modeName(position)));
        return;
    }
    dispatchMode(position);
}

void G30ControlSession::dispatchMode(int position)
{
    if (!_vehicle || !fresh() || !_authorized || !G30CommandState::modeAllowed(position))
        return;
    const QString mode = modeName(position);
    if (mode.isEmpty())
        return;
    if (_vehicle->flightMode() == mode) {
        setStatus(tr("实际模式已为 %1，无需重复请求").arg(mode));
        return;
    }
    if (!_command.begin(G30CommandState::Kind::Mode, _clock.elapsed()))
        return;
    _requestedMode = mode;
    _dispatchedAt = _clock.elapsed();
    ++_requestGeneration;
    setStatus(tr("已请求 %1，等待请求后的飞控心跳确认").arg(mode));
    _vehicle->setFlightMode(mode);
    requestPromptFeedback();
}

void G30ControlSession::requestPromptFeedback()
{
    const quint64 generation = _requestGeneration;
    // One read-only request after the FC has had a chance to process the mode command.
    // No periodic rate change: unsupported requests fall back to the normal heartbeat.
    QTimer::singleShot(150, this, [this, generation]() {
        if (generation != _requestGeneration || !_command.pending() || !_authorized || !fresh() || !_vehicle)
            return;
        _vehicle->sendMavCommand(_vehicle->defaultComponentId(), MAV_CMD_REQUEST_MESSAGE, false,
                                 static_cast<float>(MAVLINK_MSG_ID_HEARTBEAT));
    });
}

void G30ControlSession::requestArmed(bool arm, bool axesCentered, bool throttleReady)
{
    if (!_authorized || !fresh()) {
        setStatus(tr("上锁/解锁未发送：操纵未启用或目标心跳失效"));
        return;
    }
    if (_command.pending() || _queued.exists()) {
        setStatus(tr("上锁/解锁未发送：模式或命令事务尚未结束，请稍后重新拨动"));
        return;
    }
    if (offboard()) {
        setStatus(tr("上锁/解锁未发送：Offboard 控制交接尚未开放"));
        return;
    }
    if (_vehicle->armed() == arm) {
        setStatus(arm ? tr("实际状态已为解锁") : tr("实际状态已为上锁"));
        return;
    }
    if (!arm && _vehicle->flying()) {
        setStatus(tr("普通上锁未发送：飞机仍在飞行"));
        return;
    }
    if (!axesCentered || !throttleReady) {
        setStatus(tr("上锁/解锁未发送：三轴需回中，自稳油门最低，其他模式油门回中"));
        return;
    }
    if (!_command.begin(arm ? G30CommandState::Kind::Arm : G30CommandState::Kind::Disarm, _clock.elapsed()))
        return;
    _requestedArmed = arm;
    _dispatchedAt = _clock.elapsed();
    ++_requestGeneration;
    setStatus(arm ? tr("已请求普通解锁，等待实际状态确认") : tr("已请求普通上锁，等待实际状态确认"));
    _vehicle->setArmed(arm, true);
    requestPromptFeedback();
}

void G30ControlSession::observeMessage(const mavlink_message_t& message)
{
    if (!_vehicle || message.sysid != _vehicle->id() || message.compid != _vehicle->defaultComponentId() ||
        message.msgid != MAVLINK_MSG_ID_HEARTBEAT)
        return;
    _heartbeatAt = _clock.elapsed();
    const bool wasPending = _command.pending();
    const bool matches = _command.kind() == G30CommandState::Kind::Mode ? _vehicle->flightMode() == _requestedMode
                                                                        : _vehicle->armed() == _requestedArmed;
    _command.heartbeat(matches);
    if (wasPending && !_command.pending()) {
        _lastFeedbackMs = _clock.elapsed() - _dispatchedAt;
        qCInfo(G30ControlSessionLog) << "State confirmation latency ms" << _lastFeedbackMs;
        setStatus(_command.kind() == G30CommandState::Kind::Mode
                      ? tr("实际模式已确认：%1").arg(_vehicle->flightMode())
                      : (_vehicle->armed() ? tr("实际解锁已确认") : tr("实际上锁已确认")));
    }
    emit changed();
}

void G30ControlSession::tick(int physicalMode, bool modeSettled)
{
    if (!_authorized)
        return;
    if (!fresh()) {
        _authorized = false;
        _command.cancel();
        clearQueuedMode();
        setStatus(tr("目标心跳失效，操纵权限已撤销，请恢复后重新启用"));
        return;
    }
    const bool wasPending = _command.pending();
    _command.tick(_clock.elapsed());
    if (wasPending && !_command.pending()) {
        clearQueuedMode();
        setStatus(tr("命令未在 5 秒内得到实际状态确认；查看飞控拒绝提示，需重新拨动"));
        return;
    }
    if (!_queued.exists())
        return;
    if (!_queued.valid(physicalMode, _clock.elapsed())) {
        clearQueuedMode();
        setStatus(tr("等待中的模式意图已过期或档位已改变，未补发"));
        return;
    }
    if (!_command.pending() && modeSettled) {
        const int position = _queued.position();
        clearQueuedMode();
        dispatchMode(position);
    }
}

QVariantMap G30ControlSession::snapshot() const
{
    const bool telemetryFresh = fresh();
    const bool sending = manualAllowed();
    return {{"targetId", _vehicle ? _vehicle->id() : -1},
            {"actualMode", telemetryFresh ? _vehicle->flightMode() : tr("未知／心跳失效")},
            {"armedState", telemetryFresh ? (_vehicle->armed() ? tr("已解锁") : tr("已上锁")) : tr("未知")},
            {"telemetryFresh", telemetryFresh},
            {"authorized", _authorized},
            {"manualSending", sending},
            {"pending", _command.pending()},
            {"queuedMode", _queued.exists() ? modeName(_queued.position()) : QString()},
            {"requestedMode", _requestedMode},
            {"offboardReady", false},
            {"lastFeedbackMs", _lastFeedbackMs},
            {"transactionStatus", _status},
            {"authority", !_authorized      ? tr("操纵未启用")
                          : offboard()      ? tr("Offboard：本地主摇杆暂停")
                          : !telemetryFresh ? tr("目标反馈失效")
                                            : tr("本地主摇杆控制")}};
}

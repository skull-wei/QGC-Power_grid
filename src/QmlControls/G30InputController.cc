#include "G30InputController.h"

#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtGui/QGuiApplication>

#include "AppSettings.h"
#include "Fact.h"
#include "FirmwarePlugin.h"
#include "FlightModeDisplay.h"
#include "G30FlightInput.h"
#include "JoystickManager.h"
#include "LinkInterface.h"
#include "MultiVehicleManager.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"
#ifdef Q_OS_ANDROID
#include <QtCore/QJniObject>
#endif

G30InputController::G30InputController(QObject* parent) : QObject(parent)
{
    _flightStatus = tr("未启用飞行输入");
    _switchClock.start();
    connect(SettingsManager::instance()->appSettings()->g30FlightInputProtocol(), &Fact::rawValueChanged, this,
            [this]() {
                stopFlight(tr("输入协议已切换，请回中后重新启用；先在上锁状态核对通道"));
                emit flightInputProtocolChanged();
            });
    _controlSession.setVehicle(MultiVehicleManager::instance()->activeVehicle());
    connect(&_controlSession, &G30ControlSession::changed, this, [this]() {
        refreshControlState();
        emit flightChanged();
    });
    connect(&_timer, &QTimer::timeout, this, &G30InputController::updateSnapshot);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) {
            stopFlight(tr("应用已离开前台，请回中后重新启用"));
            _mechanism.stop("application_paused");
            refreshMechanism();
        }
    });
    connect(MultiVehicleManager::instance(), &MultiVehicleManager::activeVehicleChanged, this, [this]() {
        stopFlight(tr("当前飞机已变化，请回中后重新启用"));
        _controlSession.setVehicle(MultiVehicleManager::instance()->activeVehicle());
        _mechanism.stop("target_changed");
        refreshMechanism();
    });

#ifdef Q_OS_ANDROID
    // 仅自动采集本地通道，操纵权限仍需手动启用。
    if (SettingsManager::instance()->appSettings()->g30AutoStartInput()->rawValue().toBool()
        && QNativeInterface::QAndroidApplication::isActivityContext()) {
        const QJniObject context = QNativeInterface::QAndroidApplication::context();
        if (context.isValid()) {
            QJniObject::callStaticMethod<void>("org/mavlink/qgroundcontrol/G30InputBridge", "requestAutoStart",
                                               "(Landroid/app/Activity;)V", context.object());
        }
    }
#endif
    _timer.start(100);
    updateSnapshot();
}

void G30InputController::setEnabled(bool enabled)
{
    if (!enabled) {
        stopFlight(tr("采集已停止；飞行输入已关闭"));
        _mechanism.stop("input_lost");
        refreshMechanism();
    }
#ifdef Q_OS_ANDROID
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    QJniObject::callStaticMethod<void>("org/mavlink/qgroundcontrol/G30InputBridge", "setEnabled",
                                       "(Landroid/app/Activity;Z)V", context.object(), jboolean(enabled));
#else
    Q_UNUSED(enabled)
#endif
}

void G30InputController::captureReference()
{
#ifdef Q_OS_ANDROID
    QJniObject::callStaticMethod<void>("org/mavlink/qgroundcontrol/G30InputBridge", "captureReference", "()V");
#endif
}

QString G30InputController::flightBlockReason() const
{
    if (QGuiApplication::applicationState() != Qt::ApplicationActive) {
        return tr("应用未处于前台");
    }
    if (!_snapshot.value("valid").toBool()) {
        return tr("摇杆数据失效，请恢复采集并重新启用");
    }
    const QVariantList channels = _snapshot.value("channels").toList();
    if (channels.size() < 4) {
        return tr("主摇杆通道不足");
    }
    for (int i = 0; i < 4; ++i) {
        if (!G30FlightInput::validChannel(channels[i].toInt())) {
            return tr("主摇杆通道超出有效范围");
        }
    }
    Vehicle* vehicle = MultiVehicleManager::instance()->activeVehicle();
    if (!vehicle || !MultiVehicleManager::instance()->activeVehicleAvailable()) {
        return tr("没有可用的当前飞机");
    }
    const auto link = vehicle->vehicleLinkManager()->primaryLink().lock();
    if (!link || vehicle->vehicleLinkManager()->communicationLost() || link->linkConfiguration()->isHighLatency()) {
        return tr("飞机链路不可用于实时控制");
    }
    if (flightInputProtocol() == 1 &&
        (mavlink_get_channel_status(link->mavlinkChannel())->flags & MAVLINK_STATUS_FLAG_OUT_MAVLINK1)) {
        return tr("ACFly专用输入需要MAVLink 2，请等待协议协商完成后再启用");
    }
    if (JoystickManager::instance()->activeJoystickEnabledForActiveVehicle() ||
        SettingsManager::instance()->appSettings()->virtualJoystick()->rawValue().toBool()) {
        return tr("请先关闭 QGC 普通摇杆和虚拟摇杆输入");
    }
    return {};
}

void G30InputController::stopFlight(const QString& reason)
{
    _enableModeSync.cancel();
    _armSwitch.reset();
    _modeSwitch.reset();
    _controlSession.setAuthorized(false);
    _flightEnabled = false;
    _flightVehicle.clear();
    _flightStatus = reason;
    emit flightChanged();
}

void G30InputController::setFlightEnabled(bool enabled)
{
    if (!enabled) {
        stopFlight(tr("已停止发送；这不是电机停转命令"));
        return;
    }
    updateSnapshot();
    const QString reason = flightBlockReason();
    if (!reason.isEmpty()) {
        stopFlight(reason);
        return;
    }
    if (!_controlSession.snapshot().value("telemetryFresh").toBool()) {
        stopFlight(tr("等待当前飞机的新鲜心跳后再启用"));
        return;
    }
    const QVariantList channels = _snapshot.value("channels").toList();
    Vehicle* vehicle = MultiVehicleManager::instance()->activeVehicle();
    if (!vehicle) {
        stopFlight(tr("没有可用的当前飞机"));
        return;
    }
    const QString stabilizedMode = vehicle->stabilizedFlightMode();
    const bool stabilized = !stabilizedMode.isEmpty() && vehicle->flightMode() == stabilizedMode;
    if (!G30FlightInput::enablePose(channels[0].toInt(), channels[1].toInt(), channels[2].toInt(), channels[3].toInt(),
                                    vehicle->armed(), stabilized)) {
        stopFlight(tr("请将横滚、俯仰、偏航回中；油门回中，或在未解锁的自稳模式下拉至最低"));
        return;
    }
    _flightVehicle = MultiVehicleManager::instance()->activeVehicle();
    _flightSession = _snapshot.value("session", -1).toInt();
    _lastSentSample = -1;
    _sentSamples = 0;
    _armSwitch.reset();
    _modeSwitch.reset();
    _controlSession.setAuthorized(true);
    _enableModeSync.begin(vehicle->armed(), _switchClock.elapsed());
    _flightEnabled = true;
    _flightStatus = tr("操纵已启用；主摇杆实际发送状态见控制权限");
    emit flightChanged();
}

void G30InputController::updateFlight()
{
    if (!_flightEnabled) {
        return;
    }
    const QString reason = flightBlockReason();
    if (!reason.isEmpty()) {
        stopFlight(reason);
        return;
    }
    Vehicle* vehicle = _flightVehicle.data();
    if (!vehicle || vehicle != MultiVehicleManager::instance()->activeVehicle() ||
        _flightSession != _snapshot.value("session", -1).toInt()) {
        stopFlight(tr("飞机或采集会话已变化，请重新启用"));
        return;
    }
    const QVariantList channels = _snapshot.value("channels").toList();
    const int modePosition = channels.size() >= 6 ? G30SwitchEdge::position(channels[5].toInt()) : -1;
    const bool settled = channels.size() >= 6 && _modeSwitch.settled(channels[5].toInt());
    _controlSession.tick(modePosition, settled);
    if (!_controlSession.snapshot().value("authorized").toBool()) {
        stopFlight(tr("目标反馈失效，操纵已退出，请恢复后重新启用"));
        return;
    }
    const qint64 sample = _snapshot.value("samples").toLongLong();
    if (sample == _lastSentSample)
        return;
    _lastSentSample = sample;
    updateSwitches(vehicle, channels);
    if (_controlSession.manualAllowed()) {
        const auto axes =
            G30FlightInput::map(channels[0].toInt(), channels[1].toInt(), channels[2].toInt(), channels[3].toInt());
        const bool acfly = flightInputProtocol() == 1;
        // K9 firmware selects the pre-calibrated MvlACFly receiver using extension bit 7.
        // Passing aux6=0 sets that bit through the standard encoder; other extensions stay unset.
        vehicle->sendJoystickDataThreadSafe(axes.roll, axes.pitch, axes.yaw,
                                            G30FlightInput::wireThrust(axes.thrust, acfly), 0, 0, qQNaN(), qQNaN(),
                                            qQNaN(), qQNaN(), qQNaN(), qQNaN(), qQNaN(), acfly ? 0.0f : qQNaN());
        ++_sentSamples;
    }
    emit flightChanged();
}

void G30InputController::updateSwitches(Vehicle* vehicle, const QVariantList& channels)
{
    if (!vehicle || channels.size() < 6) {
        _armSwitch.reset();
        _modeSwitch.reset();
        return;
    }
    const auto now = _switchClock.elapsed();
    const int armAction = _armSwitch.observe(channels[4].toInt(), now);
    const int edgeMode = _modeSwitch.observe(channels[5].toInt(), now);
    const bool wasSynchronizing = _enableModeSync.pending();
    const int initialMode = _enableModeSync.take(vehicle->armed(), _modeSwitch.settled(channels[5].toInt()),
                                                 G30SwitchEdge::position(channels[5].toInt()), now);
    const int modeAction = initialMode >= 0 ? initialMode : edgeMode;
    if (modeAction >= 0)
        _controlSession.requestMode(modeAction);
    if (armAction < 0 || armAction == 1)
        return;
    // A simultaneous edge never arms against an unconfirmed mode request.
    if (modeAction >= 0 || wasSynchronizing)
        return;
    const bool stabilized =
        !vehicle->stabilizedFlightMode().isEmpty() && vehicle->flightMode() == vehicle->stabilizedFlightMode();
    const bool axesCentered = G30FlightInput::centered(channels[0].toInt()) &&
                              G30FlightInput::centered(channels[1].toInt()) &&
                              G30FlightInput::centered(channels[3].toInt());
    const bool throttleReady = stabilized ? channels[2].toInt() <= 1070 : G30FlightInput::centered(channels[2].toInt());
    _controlSession.requestArmed(armAction == 2, axesCentered, throttleReady);
}

void G30InputController::updateSnapshot()
{
#ifdef Q_OS_ANDROID
    const QString json = QJniObject::callStaticObjectMethod("org/mavlink/qgroundcontrol/G30InputBridge", "getSnapshot",
                                                            "()Ljava/lang/String;")
                             .toString();
    if (json != _lastJson) {
        _lastJson = json;
        _snapshotAge.restart();
    }
    _snapshot = QJsonDocument::fromJson(json.toUtf8()).object().toVariantMap();
    const qint64 age = _snapshot.value("ageMs", -1).toLongLong();
    if (age >= 0 && _snapshotAge.isValid()) {
        const qint64 effectiveAge = age + _snapshotAge.elapsed();
        _snapshot.insert("ageMs", effectiveAge);
        _snapshot.insert("valid", _snapshot.value("valid").toBool() && effectiveAge < 500);
    }
#else
    _snapshot = {{"error", tr("G30 input is available on Android")}};
#endif
    updateFlight();
    refreshMechanism();
    refreshControlState();
    emit snapshotChanged();
}

void G30InputController::refreshControlState()
{
    QVariantMap state = _controlSession.snapshot();
    const QVariantList channels = _snapshot.value("channels").toList();
    const bool inputValid = _snapshot.value("valid").toBool();
    const int position = inputValid && channels.size() >= 6 ? G30SwitchEdge::position(channels[5].toInt()) : -1;
    state.insert("enableModeSyncPending", _enableModeSync.pending());
    state.insert("inputRunning", _snapshot.value("running").toBool());
    state.insert("inputRequested", _snapshot.value("requested").toBool());
    state.insert("inputRecovering", _snapshot.value("recovering").toBool());
    state.insert("inputValid", inputValid);
    state.insert("physicalMode", position);
    Vehicle* vehicle = MultiVehicleManager::instance()->activeVehicle();
    QString expectedMode;
    if (vehicle) {
        auto* plugin = vehicle->firmwarePlugin();
        expectedMode = position == 0   ? plugin->stabilizedFlightMode()
                       : position == 1 ? plugin->offboardFlightMode()
                       : position == 2 ? plugin->positionFlightMode()
                                       : QString();
    }
    state.insert("physicalModeMatchesActual", state.value("telemetryFresh").toBool() && !expectedMode.isEmpty() &&
                                                  state.value("actualMode").toString() == expectedMode);
    state.insert("physicalModeName", position == 0   ? tr("自稳")
                                     : position == 1 ? tr("Offboard")
                                     : position == 2 ? tr("Position")
                                                     : tr("未知／过渡档"));
    const bool telemetryFresh = state.value("telemetryFresh").toBool();
    const bool showStickReadiness = !vehicle || !telemetryFresh || !vehicle->armed();
    bool sticksReady = false;
    QString stickReadinessText;
    if (showStickReadiness) {
        if (!inputValid || channels.size() < 4) {
            stickReadinessText = tr("摇杆未就绪：输入失效");
        } else if (!vehicle || !telemetryFresh) {
            stickReadinessText = tr("摇杆未就绪：等待飞控状态");
        } else {
            bool channelsValid = true;
            for (int i = 0; i < 4; ++i) {
                channelsValid = channelsValid && G30FlightInput::validChannel(channels[i].toInt());
            }
            const QString stabilizedMode = vehicle->stabilizedFlightMode();
            const bool stabilized = !stabilizedMode.isEmpty() && vehicle->flightMode() == stabilizedMode;
            const QString offboardMode = vehicle->firmwarePlugin()->offboardFlightMode();
            const bool offboard = !offboardMode.isEmpty() && vehicle->flightMode() == offboardMode;
            if (!channelsValid) {
                stickReadinessText = tr("摇杆未就绪：通道超出范围");
            } else if (offboard) {
                stickReadinessText = tr("摇杆未就绪：Offboard交接未开放");
            } else if (!G30FlightInput::centered(channels[0].toInt()) ||
                       !G30FlightInput::centered(channels[1].toInt()) ||
                       !G30FlightInput::centered(channels[3].toInt())) {
                stickReadinessText = tr("摇杆未就绪：横滚、俯仰、偏航回中");
            } else if (stabilized ? channels[2].toInt() > 1070 : !G30FlightInput::centered(channels[2].toInt())) {
                stickReadinessText = stabilized ? tr("摇杆未就绪：油门拉至最低") : tr("摇杆未就绪：油门回中");
            } else {
                sticksReady = true;
                stickReadinessText = tr("摇杆已就绪");
            }
        }
    }
    state.insert("showStickReadiness", showStickReadiness);
    state.insert("sticksReady", sticksReady);
    state.insert("stickReadinessText", stickReadinessText);
    const int displaySession = _snapshot.value("session", -1).toInt();
    const qint64 displaySample = _snapshot.value("samples", -1).toLongLong();
    if (!inputValid || channels.size() < 6 || displaySession != _displaySession) {
        _displayModeSwitch.reset();
        _displaySample = -1;
    }
    _displaySession = displaySession;
    if (inputValid && channels.size() >= 6 && displaySample != _displaySample) {
        _displayModeSwitch.observe(channels[5].toInt(), _switchClock.elapsed());
        _displaySample = displaySample;
    }
    state.insert("modeSettled", inputValid && channels.size() >= 6 && _displayModeSwitch.settled(channels[5].toInt()));
    if (_controlState != state) {
        _controlState = state;
        emit controlStateChanged();
    }
}

void G30InputController::setMechanismEnabled(bool enabled)
{
    const auto channels = _snapshot.value("channels").toList();
    if (!enabled)
        _mechanism.stop("disabled");
    else
        _mechanism.enable(_snapshot.value("valid").toBool() && channels.size() >= 16,
                          channels.size() >= 16 ? channels[13].toInt() : 0,
                          channels.size() >= 16 ? channels[15].toInt() : 0, _snapshot.value("session", -1).toInt());
    refreshMechanism();
}

void G30InputController::setMechanismScenario(bool bearing, bool liftOff)
{
    _mechanism.scenario(bearing, liftOff);
    refreshMechanism();
}

void G30InputController::setMechanismTimeout(bool enabled)
{
    _mechanism.timeout = enabled;
    refreshMechanism();
}

void G30InputController::injectMechanismFault()
{
    _mechanism.injectFault();
    refreshMechanism();
}

void G30InputController::resetMechanismFault()
{
    _mechanism.resetFault();
    refreshMechanism();
}

void G30InputController::refreshMechanism()
{
    const auto channels = _snapshot.value("channels").toList();
    const bool valid = _snapshot.value("valid").toBool() && channels.size() >= 16 &&
                       QGuiApplication::applicationState() == Qt::ApplicationActive;
    _mechanism.feed(valid, _snapshot.value("session", -1).toInt(), valid ? channels[6].toInt() : 0,
                    valid ? channels[7].toInt() : 0, valid ? channels[13].toInt() : 0, valid ? channels[15].toInt() : 0,
                    _switchClock.elapsed());
    const QMap<QString, QString> texts{
        {"disabled", tr("机构操纵未启用")},
        {"enabled", tr("机构操纵已启用")},
        {"input_invalid", tr("需要有效的16通道输入")},
        {"input_lost", tr("输入失效，已停止；恢复后需重新启用")},
        {"center_auxiliary_axes", tr("请将CH14和CH16回中后启用")},
        {"ready", tr("模拟就绪")},
        {"clamping", tr("模拟夹紧微调")},
        {"opening", tr("模拟松开微调")},
        {"walking", tr("模拟行走")},
        {"wheel_interlock", tr("滚轮受限：需模拟承载、退出升力，且两大舵机夹紧位置至少90%")},
        {"center_wheel_to_authorize", tr("请先将CH16回中，再请求行走")},
        {"simulated_fault", tr("模拟故障：保持夹爪位置，滚轮停止")},
        {"simulated_timeout", tr("模拟反馈超时：已停止，需要复位并重新启用")},
        {"waiting_simulated_feedback", tr("等待模拟反馈")},
        {"fault_reset_required", tr("请先复位故障")},
        {"application_paused", tr("应用离开前台，机构操纵已停止")},
        {"target_changed", tr("目标变化，机构操纵已停止")}};
    QVariantMap state{{"enabled", _mechanism.enabled},
                      {"fault", _mechanism.fault},
                      {"status", texts.value(QString::fromStdString(_mechanism.status))},
                      {"front", _mechanism.front},
                      {"rear", _mechanism.rear},
                      {"clampInput", _mechanism.clampInput},
                      {"wheelTarget", _mechanism.wheelTarget},
                      {"wheelActual", _mechanism.wheelActual},
                      {"bearing", _mechanism.bearing},
                      {"liftOff", _mechanism.liftOff},
                      {"timeout", _mechanism.timeout},
                      {"l1", _mechanism.ratchet[0]},
                      {"l2", _mechanism.ratchet[1]},
                      {"l1Target", _mechanism.ratchetTarget[0]},
                      {"l2Target", _mechanism.ratchetTarget[1]}};
    if (state != _mechanismState) {
        _mechanismState = state;
        emit mechanismChanged();
    }
}

QString G30InputController::flightModeDisplayText(const QString& mode, Vehicle* vehicle) const
{
    return FlightModeDisplay::bilingual(mode, vehicle ? vehicle->firmwarePlugin() : nullptr);
}

int G30InputController::flightInputProtocol() const
{
    return SettingsManager::instance()->appSettings()->g30FlightInputProtocol()->rawValue().toInt();
}

void G30InputController::setFlightInputProtocol(int protocol)
{
    if (protocol == 0 || protocol == 1) {
        SettingsManager::instance()->appSettings()->g30FlightInputProtocol()->setRawValue(protocol);
    }
}

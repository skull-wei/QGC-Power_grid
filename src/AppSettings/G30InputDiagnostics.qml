pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QGC
import QGroundControl
import QGroundControl.Controls
import QGroundControl.FactControls

SettingsPage {
    id: root
    objectName: "settingsPage_G30Input"
    readonly property var input: G30InputController
    readonly property var inputState: input.snapshot
    readonly property var control: input.controlState


    QGCLabel { text: qsTr("G30 遥控与机构"); font.bold: true }
    // G30 自动采集设置
    FactCheckBox {
        objectName: "g30AutoStartInput"

        text: qsTr("启动 QGC 时自动采集遥控器输入")

        fact: QGroundControl.settingsManager
                  .appSettings.g30AutoStartInput

        checkedValue: true
        uncheckedValue: false

        visible: Qt.platform.os === "android"
    }

    QGCLabel {
        text: qsTr("下次启动 QGC 时，在支持的遥控器上自动读取摇杆和拨杆数据。操纵权限仍需手动启用。")

        wrapMode: Text.WordWrap
        Layout.maximumWidth: 800

        visible: Qt.platform.os === "android"
    }
    QGCLabel { text: qsTr("主摇杆：CH1 横滚、CH2 俯仰、CH3 油门、CH4 偏航。标定 1050 / 1500 / 1950；油门中位对应 50% 行程，请先在 PX4 仿真中验证定高模式或定点模式。"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("飞控输入协议（停止飞行输入后切换）") }
    QGCComboBox {
        Layout.preferredWidth: 540
        Layout.maximumWidth: root.width
        model: [qsTr("标准 MAVLink / PX4"), qsTr("ACFly 专用（当前 K9 固件）")]
        currentIndex: root.input.flightInputProtocol
        enabled: !root.input.flightEnabled
        onActivated: function(index) { root.input.flightInputProtocol = index }
    }
    QGCLabel { text: qsTr("ACFly专用使用MAVLink 2、扩展标记0x80和-1000至1000油门。先在飞机上锁时核对接收机通道，协议选择本身不表示已具备解锁或飞行条件。"); wrapMode: Text.WordWrap; Layout.maximumWidth: root.width }
    RowLayout {
        QGCButton { objectName: "g30Start"; text: qsTr("开始采集"); onClicked: root.input.setEnabled(true) }
        QGCButton { text: qsTr("记录中位并重置范围"); enabled: root.inputState.valid ?? false; onClicked: root.input.captureReference() }
        QGCButton { objectName: "g30Stop"; text: qsTr("停止采集"); onClicked: root.input.setEnabled(false) }
    }
    QGCLabel { text: qsTr("采集：%1　连接：%2　数据：%3").arg(root.inputState.running ? "运行" : "停止").arg(root.inputState.connected ? "已连接" : "未连接").arg(root.inputState.valid ? "有效" : "失效") }
    QGCLabel { text: qsTr("数据年龄：%1 ms　有效采样：%2　平均频率：%3 Hz").arg(root.inputState.ageMs ?? -1).arg(root.inputState.samples ?? 0).arg(Number(root.inputState.hz ?? 0).toFixed(1)) }
    QGCLabel { text: root.inputState.error ?? ""; wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("自稳起飞：先选择自稳模式，三轴回中、油门最低后启用输入，再回飞行页点击解锁并确认；待实际状态显示已解锁后再逐步推油门。"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("飞行输入：%1").arg(root.input.flightStatus); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("已提交发送采样：%1；实际接收以飞控为准。退出页面保持操纵，进入后台退出。").arg(root.input.sentSamples); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    RowLayout {
        QGCButton { text: qsTr("启用主摇杆飞行输入"); enabled: !root.input.flightEnabled; onClicked: root.input.setFlightEnabled(true) }
        QGCButton { text: qsTr("停止发送飞行输入"); enabled: root.input.flightEnabled; onClicked: root.input.setFlightEnabled(false) }
    }
    QGCLabel { text: qsTr("停止发送会交由飞控处理手动输入丢失，不是电机停转。恢复采集后需重新启用；空中四轴回中，地面未解锁且处于自稳模式时也允许三轴回中、油门最低。辅助摇杆微调及按键尚未绑定。"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("左拨杆 CH5：上档上锁，中档无操作，下档解锁。右拨杆 CH6：上档自稳模式（Stabilized），中档外部控制模式（Offboard），下档定点模式（Position）。未解锁时启用操纵会同步右拨杆档位，已解锁时恢复操纵不会自动切换模式。首次读取左拨杆只记录档位。"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("目标：%1　实际模式：%2　实际解锁状态：%3").arg(root.control.targetId ?? -1).arg(root.control.actualMode ?? "未知").arg(root.control.armedState ?? "未知"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("控制权限：%1　主摇杆：%2").arg(root.control.authority ?? "未启用").arg(root.control.manualSending ? "发送中" : "停止／暂停"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("Offboard 外部控制：未就绪；本阶段中档意图会被拒绝，实际模式保持由飞控反馈决定。"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("事务：%1　等待中的模式：%2").arg(root.control.pending ? "等待飞控确认" : "空闲").arg(root.control.queuedMode || "无"); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    QGCLabel { text: qsTr("最近事务实际状态确认：%1 ms").arg(root.control.lastFeedbackMs ?? -1) }
    QGCLabel { text: qsTr("拨杆：%1").arg(root.input.switchStatus); wrapMode: Text.WordWrap; Layout.maximumWidth: 800 }
    GridLayout {
        columns: 4
        Repeater {
            model: root.inputState.channels ?? []
            delegate: QGCLabel {
                required property int index
                required property var modelData
                text: qsTr("CH%1：%2\n最小 %3 / 中位 %4 / 最大 %5").arg(index + 1).arg(modelData).arg(root.inputState.minimum?.[index] ?? "—").arg(root.inputState.reference?.[index] ?? "—").arg(root.inputState.maximum?.[index] ?? "—")
                Layout.minimumWidth: 160
                opacity: root.inputState.valid ? 1 : 0.5
            }
        }
    }
}

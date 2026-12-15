pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QGC
import QGroundControl.Controls

SettingsPage {
    id: root
    readonly property var input: G30InputController
    readonly property var stateData: input.mechanismState
    function ratchetText(value) { return value < 0 ? qsTr("未建立动作") : value > 0 ? qsTr("模拟关闭") : qsTr("模拟打开") }

    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("机构控制 · 本地模拟"); font.bold: true }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("使用真实G30输入驱动本地模拟，不发送执行器命令。百分比不是舵机角度或真实RPM；模拟承载、升力状态不是飞控反馈。") }
    RowLayout {
        QGCButton { text: qsTr("开始采集"); onClicked: root.input.setEnabled(true) }
        QGCButton { text: qsTr("启用机构操纵"); enabled: !root.stateData.enabled; onClicked: root.input.setMechanismEnabled(true) }
        QGCButton { text: qsTr("停止机构操纵"); onClicked: root.input.setMechanismEnabled(false) }
    }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: root.stateData.status ?? "" }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("L1/CH7：目标 %1，反馈 %2").arg(root.ratchetText(root.stateData.l1Target ?? -1)).arg(root.ratchetText(root.stateData.l1 ?? -1)) }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("L2/CH8：目标 %1，反馈 %2").arg(root.ratchetText(root.stateData.l2Target ?? -1)).arg(root.ratchetText(root.stateData.l2 ?? -1)) }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("模拟约定：1950=关闭、1050=打开，仅用于验证点击自锁。首次保持值只记录；实机极性与位置尚未标定。") }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("CH14夹紧输入：%1%　前大舵机：%2%　后大舵机：%3%").arg(Math.round((root.stateData.clampInput ?? 0)*100)).arg(Number(root.stateData.front ?? 0).toFixed(1)).arg(Number(root.stateData.rear ?? 0).toFixed(1)) }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("前推两大舵机共同增加夹紧位置，后拉减少，回中停止微调并保持当前模拟位置。") }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("CH16滚轮：请求 %1%　模拟反馈 %2%").arg(Math.round((root.stateData.wheelTarget ?? 0)*100)).arg(Math.round((root.stateData.wheelActual ?? 0)*100)) }
    QGCCheckBox { text: qsTr("模拟：已确认承载"); checked: root.stateData.bearing ?? false; onClicked: root.input.setMechanismScenario(checked, root.stateData.liftOff ?? false) }
    QGCCheckBox { text: qsTr("模拟：飞行动力已退出升力"); checked: root.stateData.liftOff ?? false; onClicked: root.input.setMechanismScenario(root.stateData.bearing ?? false, checked) }
    QGCLabel { Layout.fillWidth: true; Layout.preferredWidth: root.width; Layout.maximumWidth: root.width; wrapMode: Text.WordWrap; text: qsTr("模拟行走还要求两大舵机位置≥90%，条件满足后CH16先回中再推杆。停止滚轮保持夹爪与棘轮位置。") }
    QGCCheckBox { text: qsTr("注入模拟反馈超时"); checked: root.stateData.timeout ?? false; onClicked: root.input.setMechanismTimeout(checked) }
    RowLayout {
        QGCButton { text: qsTr("注入模拟故障"); onClicked: root.input.injectMechanismFault() }
        QGCButton { text: qsTr("复位故障"); enabled: root.stateData.fault ?? false; onClicked: root.input.resetMechanismFault() }
    }
}

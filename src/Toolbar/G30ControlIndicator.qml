pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

Item {
    id: root

    readonly property var input: G30InputController
    readonly property var controlState: input.controlState
    readonly property var sample: input.snapshot


    // G30 本地采集状态
    readonly property string acquisitionStatus: {
        if (controlState.inputRecovering)
            return qsTr("正在恢复")

        if (!controlState.inputRunning)
            return controlState.inputRequested
                    ? qsTr("正在启动")
                    : qsTr("未启动")

        if (!controlState.inputValid)
            return qsTr("等待有效输入")

        return qsTr("正常")
    }

    // 飞控通讯状态
    readonly property string connectionStatus: {
        if (!controlState.telemetryFresh)
            return qsTr("等待有效反馈")

        return qsTr("正常")
    }

    // 手动操纵状态
    readonly property string operationStatus: {
        if (!controlState.authorized)
            return qsTr("未启用")

        if (!controlState.manualSending)
            return qsTr("输入暂停")

        return qsTr("已启用")
    }

    // 第一阶段仅在 Android 上显示入口。
    property bool showIndicator: Qt.platform.os === "android"

    readonly property string summary: {
        if (controlState.inputRecovering)
            return qsTr("采集恢复中")
        if (!controlState.inputRunning)
            return qsTr("采集未启动")
        if (!controlState.inputValid)
            return qsTr("输入失效")
        if (!controlState.telemetryFresh)
            return qsTr("等待飞控")
        if (controlState.authorized && controlState.manualSending)
            return qsTr("操纵已启用")
        if (controlState.authorized)
            return qsTr("输入暂停")
        return qsTr("操纵未启用")
    }

    implicitWidth: summaryLabel.implicitWidth
                   + ScreenTools.defaultFontPixelWidth * 2

    width: implicitWidth

    QGCPalette {
        id: palette
    }

    QGCLabel {
        id: summaryLabel

        anchors.centerIn: parent
        text: qsTr("G30\n%1").arg(root.summary)
        horizontalAlignment: Text.AlignHCenter
        font.pointSize: ScreenTools.smallFontPointSize

        color: {
            if (root.controlState.authorized && root.controlState.manualSending)
                return palette.text
            return palette.warningText
        }
    }

    MouseArea {
        anchors.fill: parent

        onClicked: {
            mainWindow.showIndicatorDrawer(controlPanel, root)
        }
    }

    Component {
        id: controlPanel

        ToolIndicatorPage {
            contentComponent: SettingsGroupLayout {
                heading: qsTr("G30 遥控器")

                ColumnLayout {
                    spacing: ScreenTools.defaultFontPixelHeight / 2

                    // 本地遥控器采集状态
                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("遥控器输入：%1").arg(
                                  root.acquisitionStatus)

                        color: root.controlState.inputRunning
                               && root.controlState.inputValid
                               && !root.controlState.inputRecovering
                               ? palette.text
                               : palette.warningText

                        wrapMode: Text.WordWrap
                    }

                    // 飞控通讯状态
                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("飞控通讯：%1").arg(
                                  root.connectionStatus)

                        color: root.controlState.telemetryFresh
                               ? palette.text
                               : palette.warningText

                        wrapMode: Text.WordWrap
                    }

                    // 手动操纵状态
                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("手动操纵：%1").arg(
                                  root.operationStatus)

                        color: root.controlState.authorized
                               && root.controlState.manualSending
                               ? palette.text
                               : palette.warningText

                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true
                        text: root.controlState.telemetryFresh
                            ? qsTr("当前飞机：%1").arg(root.controlState.targetId)
                            : qsTr("当前飞机：等待有效反馈")
                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        text: root.controlState.telemetryFresh
                            ? qsTr("实际模式：%1").arg(
                                  root.controlState.actualMode ?? qsTr("未知"))
                            : qsTr("实际模式：未知／反馈失效")

                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("飞控状态：%1").arg(
                                  root.controlState.telemetryFresh
                                  ? root.controlState.armedState
                                  : qsTr("未知／反馈失效"))

                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        visible: root.controlState.showStickReadiness ?? false
                        text: root.controlState.stickReadinessText ?? ""
                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("操纵说明：%1").arg(
                                  root.input.flightStatus)

                        wrapMode: Text.WordWrap
                    }

                    QGCButton {
                        Layout.fillWidth: true

                        text: root.input.flightEnabled
                              ? qsTr("停止操纵输入")
                              : qsTr("启用操纵")

                        enabled: root.input.flightEnabled
                                 || (root.controlState.inputRunning
                                     && root.controlState.inputValid
                                     && !root.controlState.inputRecovering
                                     && root.controlState.telemetryFresh)

                        onClicked: {
                            root.input.setFlightEnabled(
                                !root.input.flightEnabled)
                        }
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("启用操纵不等于解锁。停止操纵输入只停止发送，不是电机停转。")
                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("拨杆反馈：%1").arg(
                                  root.input.switchStatus)

                        wrapMode: Text.WordWrap
                    }

                    QGCLabel {
                        Layout.fillWidth: true

                        text: qsTr("采集信息：%1").arg(
                                  root.sample.error ?? "")

                        visible: (root.sample.error ?? "") !== ""
                        wrapMode: Text.WordWrap
                    }

                    QGCButton {
                        Layout.fillWidth: true

                        text: qsTr("开始采集")

                        visible: !(root.controlState.inputRunning ?? false)
                                 && !(root.controlState.inputRecovering ?? false)
                                 && !(root.controlState.inputRequested ?? false)

                        onClicked: root.input.setEnabled(true)
                    }
                }
            }
        }
    }
}
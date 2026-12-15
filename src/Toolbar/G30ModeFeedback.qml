pragma ComponentBehavior: Bound

import QtQuick
import QGC
import QGroundControl.Controls

Item {
    id: root
    property string actualMode: ""
    property var vehicle: null
    property color textColor: palette.text
    property real fontPointSize: ScreenTools.largeFontPointSize
    readonly property var control: G30InputController.controlState
    readonly property bool feedbackVisible: (control.inputRunning ?? false) || (control.inputRequested ?? false)
    readonly property bool readinessVisible: feedbackVisible && (control.showStickReadiness ?? false)
    readonly property string feedbackState: control.inputRecovering ? qsTr("采集恢复中")
        : !control.inputValid ? qsTr("输入失效")
        : control.physicalMode === 1 ? qsTr("未就绪")
        : !control.authorized ? qsTr("未启用")
        : !control.modeSettled ? qsTr("识别中")
        : control.pending ? qsTr("待确认")
        : control.physicalModeMatchesActual ? qsTr("一致") : qsTr("未切换")
    implicitWidth: Math.min(Math.max(modeLabel.implicitWidth, feedbackVisible ? feedbackLabel.implicitWidth : 0,
                                    readinessVisible ? readinessLabel.implicitWidth : 0),
                            ScreenTools.defaultFontPixelWidth * 42)
    implicitHeight: modeLabel.implicitHeight + (feedbackVisible ? feedbackLabel.implicitHeight + feedbackLabel.anchors.topMargin : 0)
                    + (readinessVisible ? readinessLabel.implicitHeight : 0)

    QGCPalette { id: palette }

    QGCLabel {
        id: modeLabel
        anchors.top: parent.top
        width: parent.width
        text: G30InputController.flightModeDisplayText(root.actualMode, root.vehicle)
        color: root.textColor
        font.pointSize: root.fontPointSize
        elide: Text.ElideRight
    }
    QGCLabel {
        id: feedbackLabel
        anchors.top: modeLabel.bottom
        anchors.topMargin: root.readinessVisible ? 0 : 2
        width: parent.width
        visible: root.feedbackVisible
        text: qsTr("拨杆 %1 · %2 · %3").arg(G30InputController.flightModeDisplayText(root.control.physicalModeName ?? "未知", root.vehicle))
            .arg(root.feedbackState).arg(root.control.armedState ?? "未知")
        color: root.control.physicalMode === 1 ? "#b86b00" : root.textColor
        font.pointSize: ScreenTools.smallFontPointSize
        elide: Text.ElideRight
    }
    QGCLabel {
        id: readinessLabel
        anchors.top: feedbackLabel.bottom
        width: parent.width
        visible: root.readinessVisible
        text: root.control.stickReadinessText ?? ""
        color: root.control.sticksReady ? "#2e9d50" : "#b86b00"
        font.pointSize: ScreenTools.smallFontPointSize
        elide: Text.ElideRight
    }
}

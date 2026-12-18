import QtQuick
import QGroundControl.Controls

Column {
    id: root
    spacing: ScreenTools.defaultFontPixelHeight / 2

    // Both the vehicle summary and the setup panel supply this component.
    readonly property var frame: parent?.vehicleComponent ?? null

    QGCLabel {
        width: parent.width
        wrapMode: Text.WordWrap
        font.bold: true
        text: root.frame ? root.frame.frameDescription : qsTr("等待机架参数")
    }

    QGCLabel {
        width: parent.width
        wrapMode: Text.WordWrap
        text: qsTr("此页只读。可在“参数”中搜索 AC_UAVType 核对原始值。机架型号不能用于判断飞机是否已完成校准或可飞。")
    }
}

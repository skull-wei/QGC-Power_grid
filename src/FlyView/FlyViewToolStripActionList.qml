import QtQml.Models

import QGroundControl
import QGroundControl.Controls
import QGroundControl.Viewer3D

ToolStripActionList {
    id: _root

    signal displayPreFlightChecklist

    model: [
        Viewer3DShowAction { },
        PreFlightCheckListShowAction { onTriggered: _root.displayPreFlightChecklist() },
        GuidedToolStripAction {
            text: qsTr("解锁")
            iconSource: "/qmlimages/Armed.svg"
            visible: _guidedController._activeVehicle && !_guidedController._vehicleArmed
            enabled: _guidedController.showArm
            actionID: _guidedController.actionArm
        },
        GuidedToolStripAction {
            text: qsTr("上锁")
            iconSource: "/qmlimages/Disarmed.svg"
            visible: _guidedController.showDisarm
            enabled: _guidedController.showDisarm
            actionID: _guidedController.actionDisarm
        },
        GuidedActionTakeoff { },
        GuidedActionLand { },
        GuidedActionRTL { },
        GuidedActionPause { },
        FlyViewAdditionalActionsButton { },
        FlyViewGripperButton { }
    ]
}

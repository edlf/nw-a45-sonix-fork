import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import Sonix.Backend

// Press and hold: which noise modes holding a stem steps through. At least
// two have to stay on; a switch that would leave one goes back.
Page {
    id: page
    title: Look.t("airpods_press_and_hold")
    background: null

    StackView.onActivated: AirPods.watch()
    StackView.onDeactivated: AirPods.unwatch()

    component Mode: SwitchDelegate {
        property int bit
        Layout.fillWidth: true
        font.pixelSize: Look.menuFont
        implicitHeight: Math.max(Look.menuRow, implicitContentHeight + topPadding + bottomPadding)
        checked: (AirPods.cycle & bit) !== 0
        onToggled: {
            AirPods.setCycleMode(bit, checked)
            checked = Qt.binding(() => (AirPods.cycle & bit) !== 0)
        }
    }

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        spacing: 2

        Label {
            Layout.fillWidth: true
            Layout.margins: Look.pad
            text: Look.t("airpods_stem_note")
            wrapMode: Text.Wrap
            color: Look.dim
            font.pixelSize: 15
        }
        Mode { text: Look.t("airpods_noise_cancellation"); bit: AirPods.CycleCancellation }
        Mode { text: Look.t("airpods_transparency"); bit: AirPods.CycleTransparency }
        Mode { text: Look.t("airpods_adaptive"); bit: AirPods.CycleAdaptive }
    }
}

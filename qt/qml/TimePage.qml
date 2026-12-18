import QtQuick
import QtQuick.Controls
import Sonix.Backend

// Settings > Date and time. Back leaves the clock as it was: the wheels were
// only ever a proposal.
Page {
    id: page
    title: Look.t("date_and_time")
    background: null

    TimeSettings {
        anchors.fill: parent
        onDone: if (page.StackView.view) page.StackView.view.pop()
    }
}

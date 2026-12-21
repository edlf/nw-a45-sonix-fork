import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Sonix.Backend

// The date, the time and the zone: the Date and time page (TimePage.qml), and
// the last step of the first start (`setup`, with no way back: the clock has
// to be set before anything can be trusted). `done()` once confirmed.
//
// Manual or automatic, the tabs at the top. Automatic leaves the date, the
// time, the zone and daylight saving to the network: their cards stay, dimmed
// and deaf to the finger, following the clock, with a line saying how the
// network is doing. The 24-hour clock is the user's either way.
Item {
    id: root
    property bool setup: false
    signal done()

    readonly property bool automatic: ClockSettings.automatic
    readonly property var months: Look.t("timeset_month_names").split(/\\n|\n/)
    readonly property var ampm: Look.t("timeset_am_pm").split(/\\n|\n/)

    function range(first, last, pad) {
        var out = []
        for (var i = first; i <= last; i++)
            out.push(pad && i < 10 ? "0" + i : "" + i)
        return out
    }

    // Where the wheels are built. Given one from the start each makes its rows
    // once; seed() alone would have them made at 0 first and then again.
    readonly property var start: ClockSettings.now()

    // The wheels on what the clock says now: correcting the time by ten
    // minutes must not mean dialling in the date as well.
    function seed() {
        var n = ClockSettings.now()
        day.currentIndex = n.day - 1
        month.currentIndex = n.month - 1
        year.currentIndex = n.year - 2025
        minute.currentIndex = n.minute
        showHour(n.hour)
    }
    function showHour(h) {
        if (ClockSettings.use24h) {
            hour.currentIndex = h
        } else {
            hour.currentIndex = h % 12
            meridiem.currentIndex = h < 12 ? 0 : 1
        }
    }
    // Always 0 to 23, however it is written.
    function selectedHour() {
        if (ClockSettings.use24h)
            return hour.currentIndex
        return hour.currentIndex % 12 + (meridiem.currentIndex === 1 ? 12 : 0)
    }

    function confirm() {
        // In automatic the wheels only showed what the network said.
        if (!automatic)
            ClockSettings.setTime(year.currentIndex + 2025, month.currentIndex + 1, day.currentIndex + 1,
                                  selectedHour(), minute.currentIndex)
        ClockSettings.pageHidden()
        root.done()
    }

    Component.onCompleted: {
        ClockSettings.pageShown(root.setup)
        seed()
    }
    Component.onDestruction: ClockSettings.pageHidden()

    Connections {
        target: ClockSettings
        function onClockMoved() { root.seed() }
        function onAskEnableWifi() {
            var d = window.popup("ConfirmDialog.qml", {
                title: Look.t("timeset_enable_wifi"),
                message: Look.t("timeset_enable_wifi_note"),
                okText: Look.t("timeset_enable_wifi_button")
            })
            if (d)
                d.accepted.connect(() => ClockSettings.enableWifi())
        }
    }

    // The wheels: three values in sight, the middle one chosen. A PathView
    // of plain Text rather than a Tumbler, which costs ~25 ms a wheel to make
    // on the device; FlatWheel does not go round (AM/PM).
    component WheelText: Text {
        required property var modelData
        required property bool isCurrent
        width: parent ? parent.width : 0
        height: 50
        text: modelData
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: 22
        color: Appearance.foreground
        opacity: isCurrent ? 1 : 0.4
    }
    component Wheel: PathView {
        id: wheel
        Layout.fillWidth: true
        Layout.preferredHeight: 150
        implicitWidth: 60
        clip: true
        pathItemCount: 4
        preferredHighlightBegin: 0.5
        preferredHighlightEnd: 0.5
        highlightRangeMode: PathView.StrictlyEnforceRange
        snapMode: PathView.SnapToItem
        path: Path {
            startX: wheel.width / 2; startY: -25
            PathLine { x: wheel.width / 2; y: 175 }
        }
        delegate: WheelText {
            required property int index
            isCurrent: index === wheel.currentIndex
        }
    }
    component FlatWheel: ListView {
        id: flat
        Layout.fillWidth: true
        Layout.preferredHeight: 150
        implicitWidth: 60
        clip: true
        preferredHighlightBegin: 50
        preferredHighlightEnd: 100
        highlightRangeMode: ListView.StrictlyEnforceRange
        snapMode: ListView.SnapToItem
        boundsBehavior: Flickable.StopAtBounds
        delegate: WheelText {
            required property int index
            isCurrent: index === flat.currentIndex
        }
    }

    // One of the two tabs, as the style draws them, without a TabBar.
    component Tab: Item {
        id: tab
        property string text: ""
        property bool current: false
        signal clicked()
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        implicitHeight: 48
        Rectangle {
            anchors.fill: parent
            visible: touch.pressed
            color: Appearance.surfacePressed
        }
        Text {
            anchors.centerIn: parent
            text: tab.text
            color: tab.current ? Appearance.accent : Appearance.foreground
        }
        Rectangle {
            width: parent.width
            height: tab.current ? 2 : 1
            anchors.bottom: parent.bottom
            color: tab.current ? Appearance.accent : Appearance.surface
        }
        MouseArea { id: touch; anchors.fill: parent; onClicked: tab.clicked() }
    }

    component Card: Rectangle {
        Layout.fillWidth: true
        Layout.leftMargin: Look.pad
        Layout.rightMargin: Look.pad
        radius: 12
        color: Appearance.surface
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.implicitHeight + 24
        ScrollIndicator.vertical: ScrollIndicator {}

        ColumnLayout {
            id: column
            width: parent.width
            spacing: 10

            Text {
                visible: root.setup
                color: Appearance.foreground
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 24
                text: Look.t("date_and_time")
                font.pixelSize: 28
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                Layout.topMargin: 8
                spacing: 0
                Tab {
                    text: Look.t("timeset_manual")
                    current: !root.automatic
                    onClicked: ClockSettings.automatic = false
                }
                Tab {
                    text: Look.t("timeset_automatic")
                    current: root.automatic
                    onClicked: ClockSettings.automatic = true
                }
            }
            Text {
                visible: root.automatic
                Layout.fillWidth: true
                Layout.leftMargin: Look.pad
                Layout.rightMargin: Look.pad
                text: Look.t(ClockSettings.autoStatus)
                color: Look.dim
                font.pixelSize: 15
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
            }

            // The date.
            Card {
                implicitHeight: dateRow.implicitHeight + 8
                enabled: !root.automatic
                opacity: root.automatic ? 0.4 : 1
                RowLayout {
                    id: dateRow
                    anchors.fill: parent
                    anchors.margins: 4
                    Wheel { id: day; Layout.preferredWidth: 70; Layout.fillWidth: false; model: root.range(1, 31, false); currentIndex: root.start.day - 1 }
                    Wheel { id: month; model: root.months; currentIndex: root.start.month - 1 }
                    Wheel { id: year; Layout.preferredWidth: 100; Layout.fillWidth: false; model: root.range(2025, 2044, false); currentIndex: root.start.year - 2025 }
                }
            }

            // The time: a third wheel for AM/PM, only when needed.
            Card {
                implicitHeight: timeRow.implicitHeight + 8
                enabled: !root.automatic
                opacity: root.automatic ? 0.4 : 1
                RowLayout {
                    id: timeRow
                    anchors.fill: parent
                    anchors.margins: 4
                    Wheel {
                        id: hour
                        model: ClockSettings.use24h ? root.range(0, 23, true) : ["12"].concat(root.range(1, 11, false))
                        currentIndex: root.start.hour % (ClockSettings.use24h ? 24 : 12)
                    }
                    Text { text: ":"; font.pixelSize: 24; color: Appearance.foreground }
                    Wheel { id: minute; model: root.range(0, 59, true); currentIndex: root.start.minute }
                    FlatWheel {
                        id: meridiem
                        visible: !ClockSettings.use24h
                        model: ClockSettings.use24h ? [] : root.ampm
                    }
                }
            }

            // The zone: fixed offsets, chosen by hand; in automatic, where the
            // network located the device.
            SettingsLink {
                enabled: !root.automatic
                opacity: enabled ? 1 : 0.4
                text: Look.t("timeset_time_zone")
                value: ClockSettings.zoneText !== "" ? ClockSettings.zoneText : Look.t("timeset_not_set")
                onClicked: window.popup("TimeZoneDialog.qml", {})
            }
            // Daylight saving is one hour on top of the zone, not another zone.
            SettingsPills {
                enabled: !root.automatic
                opacity: enabled ? 1 : 0.4
                choices: [Look.t("timeset_standard_time"), Look.t("timeset_daylight_saving")]
                current: ClockSettings.dst ? 1 : 0
                onPicked: (i) => ClockSettings.dst = i === 1
            }
            SettingsToggle {
                text: Look.t("timeset_24_hour_clock")
                checked: ClockSettings.use24h
                onToggled: {
                    // Read first: a moment later the same wheels mean something else.
                    var h = root.selectedHour()
                    ClockSettings.use24h = checked
                    Qt.callLater(root.showHour, h)
                }
            }

            Pill {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 228
                Layout.topMargin: 8
                highlighted: true
                text: Look.t("confirm")
                fontSize: 18
                onClicked: root.confirm()
            }
        }
    }
}

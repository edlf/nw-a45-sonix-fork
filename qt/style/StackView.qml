import QtQuick
import QtQuick.Templates as T

// The page slides in from half a screen away and fades up, as before.
T.StackView {
    id: control

    component LineAnimation: NumberAnimation {
        duration: 200
        easing.type: Easing.OutCubic
    }

    popEnter: Transition {
        LineAnimation { property: "x"; from: (control.mirrored ? -0.5 : 0.5) * -control.width; to: 0 }
        LineAnimation { property: "opacity"; from: 0.0; to: 1.0 }
    }
    popExit: Transition {
        LineAnimation { property: "x"; from: 0; to: (control.mirrored ? -0.5 : 0.5) * control.width }
        LineAnimation { property: "opacity"; from: 1.0; to: 0.0 }
    }
    pushEnter: Transition {
        LineAnimation { property: "x"; from: (control.mirrored ? -0.5 : 0.5) * control.width; to: 0 }
        LineAnimation { property: "opacity"; from: 0.0; to: 1.0 }
    }
    pushExit: Transition {
        LineAnimation { property: "x"; from: 0; to: (control.mirrored ? -0.5 : 0.5) * -control.width }
        LineAnimation { property: "opacity"; from: 1.0; to: 0.0 }
    }
    replaceEnter: Transition {
        LineAnimation { property: "x"; from: (control.mirrored ? -0.5 : 0.5) * control.width; to: 0 }
        LineAnimation { property: "opacity"; from: 0.0; to: 1.0 }
    }
    replaceExit: Transition {
        LineAnimation { property: "x"; from: 0; to: (control.mirrored ? -0.5 : 0.5) * -control.width }
        LineAnimation { property: "opacity"; from: 1.0; to: 0.0 }
    }
}

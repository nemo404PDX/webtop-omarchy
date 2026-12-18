import QtQuick
import Quickshell
import Quickshell.Io

ShellRoot {
    id: root
    readonly property bool hypr: Quickshell.env("WEBTOP_SESSION") === "hyprland"
    property int workspace: 1
    function selectWorkspace(i) {
        if (hypr)
            Quickshell.execDetached(["hyprctl", "dispatch", "hl.dsp.focus({ workspace = " + i + " })"])
        else
            Quickshell.execDetached(["swaymsg", "workspace", "number", String(i)])
    }
    SystemClock { id: clock; precision: SystemClock.Minutes }
    Process {
        id: monitor
        command: root.hypr
            ? ["bash", "-c", "hyprctl -j activeworkspace | jq -r .id"]
            : ["bash", "-c", "swaymsg -t get_workspaces | jq '.[] | select(.focused).num'; swaymsg -mrt subscribe '[\"workspace\"]' | jq --unbuffered -r 'select(.change==\"focus\").current.num'"]
        running: true
        stdout: SplitParser { onRead: data => { if (Number(data) > 0) root.workspace = Number(data) } }
    }
    Socket {
        connected: root.hypr
        path: Quickshell.env("XDG_RUNTIME_DIR") + "/hypr/" + Quickshell.env("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket2.sock"
        parser: SplitParser { onRead: line => {
            if (line.startsWith("workspace>>")) root.workspace = Number(line.slice(11))
        }}
    }
    component Label: Text {
        color: "#c0caf5"
        font.family: "monospace"
        font.pixelSize: 13
        height: 32
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignHCenter
    }
    component Action: Rectangle {
        property alias text: label.text
        property bool active: false
        signal pressed()
        height: 28
        width: label.implicitWidth + 16
        radius: 4
        color: active ? "#7aa2f7" : mouse.containsMouse ? "#303649" : "transparent"
        Label { id: label; anchors.centerIn: parent; color: parent.active ? "#11131b" : "#c0caf5" }
        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.pressed()
        }
    }
    PanelWindow {
        anchors { left: true; right: true; top: true }
        implicitHeight: 34
        color: "#171922"
        Row {
            anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 3
            Repeater {
                model: 9
                Action {
                    required property int index
                    text: String(index + 1)
                    visible: index < 4 || active
                    active: root.workspace === index + 1
                    onPressed: root.selectWorkspace(index + 1)
                }
            }
        }
        Label {
            anchors.centerIn: parent
            visible: parent.width > 640
            text: Qt.formatDateTime(clock.date, "ddd  d MMM   HH:mm")
        }
        Row {
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 4
            Action { text: ">_ Terminal"; onPressed: Quickshell.execDetached(["foot"]) }
            Action { text: "Browser"; onPressed: Quickshell.execDetached(["bash", "/opt/webtop/launch.sh"]) }
        }
    }
}

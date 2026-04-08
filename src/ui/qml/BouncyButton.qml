import QtQuick
import QtQuick.Controls
<<<<<<< HEAD
<<<<<<< HEAD
=======
import QtMultimedia
>>>>>>> dev1

Button {
    id: root
    property bool btnState: false
<<<<<<< HEAD
=======
    readonly property url clickSoundSource: "qrc:/resources/sounds/click1.wav"
    property real soundVolume: 0.7
>>>>>>> dev1
    height: 60; width: 140
    scale: down ? 0.9 : 1.0

=======
import QtMultimedia

Button {
    id: root

    property bool btnState: false
    readonly property url clickSoundSource: "qrc:/resources/sounds/click1.wav"
    property real soundVolume: 0.7

    height: 60; width: 140
    scale: down ? 0.9 : 1.0

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

>>>>>>> dev1
    Behavior on scale {
        NumberAnimation {
            duration: 100
            easing.type: Easing.InOutBounce
        }
    }

<<<<<<< HEAD
<<<<<<< HEAD
=======
=======
>>>>>>> dev1
    SoundEffect {
        id: clickSound
        source: root.clickSoundSource
        volume: root.soundVolume
    }

<<<<<<< HEAD
>>>>>>> dev1
=======
>>>>>>> dev1
    background: Rectangle {
        color: parent.down ? "#CCCCCC" : "#FFFFFF"
        border.color: "#CCCCCC"
        border.width: 1
        radius: 15
    }
<<<<<<< HEAD
<<<<<<< HEAD
=======
    onClicked: {
        clickSound.play()
    }
>>>>>>> dev1
}
=======

    onClicked: clickSound.play()
}
>>>>>>> dev1

import QtQuick
import QtQuick.Controls

TabButton {
    id: root
    width: (font.pixelSize * 0.85) * btnTextContent.length + 20
    height: 46
    required property string btnTextContent
    checkable: true

    transform: Translate {
            id: translateY
            y: {
                if(root.checked)
                    return 10
<<<<<<< HEAD
                else if(root.hovered)
=======
                else if(root.hovered && root.enabled)
>>>>>>> dev1
                    return 5
                return 0
            }

            Behavior on y {
                NumberAnimation { duration: 150; easing.type: Easing.InOutQuad }
            }
        }

    contentItem: Text {
        text: root.btnTextContent
        font.pixelSize: 16
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        bottomLeftRadius: 15
        bottomRightRadius: 15
        border.color: "#999999"
<<<<<<< HEAD
        color: checked ? "#CCCCCC" : "#DDDDDD"
=======
        color: {
            if(checked)
                return "#E2E2E2"
            if(!enabled)
                return "#BBBBBB"
            if(!checked && enabled)
                return "#DDDDDD"
        }
>>>>>>> dev1
    }

}

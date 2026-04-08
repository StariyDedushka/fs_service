import QtQuick
import QtQuick.Controls

// TabButton {
//     id: root
//     width: (font.pixelSize * 0.85) * btnTextContent.length + 20
//     height: 50
//     required property string btnTextContent
//     checkable: true

//     transform: Translate {
//             id: translateY
//             y: {
//                 if(root.checked)
//                     return 10
//                 else if(root.hovered && root.enabled)
//                     return 5
//                 return 0
//             }
//             Behavior on y {
//                 NumberAnimation { duration: 150; easing.type: Easing.InOutQuad }
//             }
//         }

//     contentItem: Text {
//         text: root.btnTextContent
//         font.pixelSize: 16
//         horizontalAlignment: Text.AlignHCenter
//         verticalAlignment: Text.AlignVCenter
//     }

//     background: Rectangle {
//         bottomLeftRadius: 15
//         bottomRightRadius: 15
//         border.color: "#999999"
//         color: {
//             if(checked)
//                 return "#E2E2E2"
//             if(!enabled)
//                 return "#CCCCCC"
//             if(!checked && enabled && !hovered)
//                 return "#DDDDDD"
//             if(!checked && enabled && hovered)
//                 return "#DDDDEF"
//         }
//     }

// }

TabButton {
    id: root
<<<<<<< HEAD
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
=======
    width: (font.pixelSize * 0.85) * btnTextContent.length + 30
    height: 50
    required property string btnTextContent
    topPadding: 10
>>>>>>> dev1

    contentItem: Text {
        text: root.btnTextContent
        font.pixelSize: 16
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: enabled ? "black" : "#BBBBBB"
        Behavior on color {
        NumberAnimation { duration: 250 }
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
<<<<<<< HEAD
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
=======
        color: "transparent"

        Rectangle {
            anchors.fill: parent
            color: "#2aa4f5"
            opacity: {
                if(root.checked)
                    return 0.5
                else if(root.hovered)
                    return 0.2
                else
                    return 0
            }

            radius: 15
            Behavior on opacity {
                NumberAnimation { duration: 150 }
            }
        }
>>>>>>> dev1
    }
}
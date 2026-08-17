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
    width: (font.pixelSize * 0.85) * btnTextContent.length + 30
    height: 50
    required property string btnTextContent
    topPadding: 10
    property alias btnChecked: root.checked

    contentItem: Text {
        text: root.btnTextContent
        font.pixelSize: 16
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        color: enabled ? (root.checked ? AppTheme.accentDark : AppTheme.textPrimary) : "#BBBBBB"
        Behavior on color {
        NumberAnimation { duration: 250 }
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        color: "transparent"

        Rectangle {
            anchors.fill: parent
            anchors.margins: 4
            color: AppTheme.accent
            opacity: {
                if(root.checked)
                    return 0.12
                else if(root.hovered)
                    return 0.07
                else
                    return 0
            }

            radius: AppTheme.radiusControl
            Behavior on opacity {
                NumberAnimation { duration: AppTheme.animationFast }
            }
        }
    }
}
import QtQuick

// ============================================================================
// THE single insertion point for the finished help text.
//
// Replace the `sections` array below with the real content when it's ready.
// Nothing else in the Help tab (HelpPage.qml, HelpNavigation.qml,
// HelpSection.qml, HelpBlock.qml) needs to change — they only read this
// array's shape, never its content. See docs/claude/help-ui.md.
//
// Shape:
//   sections: [
//     { title: string, blocks: [ block, block, ... ] },
//     ...
//   ]
//
// A block is one of:
//   { type: "heading",      content: string }
//   { type: "text",         content: string }
//   { type: "list",         items: [string, ...] }
//   { type: "numberedList", items: [string, ...] }
//   { type: "note",         content: string }
//   { type: "warning",      content: string }
//   { type: "image",        source: string, caption: string }   // caption optional
//   { type: "link",         content: string, url: string }      // opens externally
//
// HelpBlock.qml is the single place that interprets `type` — adding a new
// block type later means adding one branch there, not touching this file's
// structure or any layout/navigation code.
// ============================================================================
QtObject {
    readonly property var sections: [
        {
            title: "ТМФЦ-102",
            blocks: [
                { type: "link", content: "https://ccbox.ru/gigrometr/gigrometr_tmfc-102", url: "https://ccbox.ru/gigrometr/gigrometr_tmfc-102" }
            ]
        },
        {
            title: "ТМФЦ-212",
            blocks: [
                { type: "link", content: "https://ccbox.ru/gigrometr/gigrometr_tmfc-212", url: "https://ccbox.ru/gigrometr/gigrometr_tmfc-212" }
            ]
        },
        {
            title: "СИ3-К",
            blocks: [
                { type: "link", content: "https://ccbox.ru/termoregistrator/", url: "https://ccbox.ru/termoregistrator/" }
            ]
        }
    ]
}

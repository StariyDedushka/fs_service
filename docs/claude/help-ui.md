# Help tab — architecture

Status: shell complete, verified (build clean, runtime smoke-test clean, zero QML
warnings). Contains no real help text — see `help-content.md` for what's still needed
and exactly where it goes.

## Why this file exists

The Help tab was built in two decoupled halves on purpose, per explicit instruction:
the visual/navigational shell first, with the real help text to be dropped in later
without touching the shell. This file documents the shell (layout, navigation,
scrolling, styling); `help-content.md` documents the content side and the one file
that needs editing when real text arrives.

## Component tree

```
HelpPage.qml                  — page shell: header, nav+content split, Flickable/scroll
├── HelpContent.qml           — DATA ONLY. The insertion point. See help-content.md.
├── HelpNavItem.qml           — one section entry in the left nav list
├── HelpSection.qml           — renders one section: title + its blocks
└── HelpBlock.qml             — renders one block, switching on block.type
```

`HelpPage.qml` owns `currentIndex`/`currentSection` and the two-pane layout. It
instantiates one `HelpContent` (the data) and feeds it to a `Repeater` (nav list) and a
`Loader` (content pane, showing whichever section is selected).

## Content model (see help-content.md for the authoritative version)

```
sections: [ { title: string, blocks: [ block, ... ] }, ... ]
block: { type: "heading"|"text"|"list"|"numberedList"|"note"|"warning"|"image", ... }
```

`HelpBlock.qml` is the single place that switches on `block.type` — a `Loader` picks
one of six inline `Component { ... }` blocks based on `block.type`, defaulting to the
`"text"` rendering for unrecognized/missing types. Adding a new block type later means
adding one more `case` + one more `Component` there; nothing else changes.

## Why a typed block array instead of Markdown

Considered and rejected for now: the project has no existing Markdown dependency, and
Qt Quick's built-in `Text { textFormat: Text.MarkdownText }` can render CommonMark
without a new library — so it was a real option. Went with a typed block array instead
because:
- Note vs. Warning need visually distinct treatment (different background/border
  color) that plain CommonMark has no syntax for without extensions.
- Image sizing needs to be predictable and bounded to the content column's width
  (`HelpBlock.qml`'s image branch computes height from aspect ratio) — Qt Quick's
  inline Markdown image rendering doesn't give the same control.
- The block vocabulary (heading/text/list/numberedList/note/warning/image) was given
  explicitly as the required content-type vocabulary; building the model around exactly
  those types is the most direct implementation of that requirement, and needs no
  parser at all.

If this turns out to be the wrong call once real content shows up (e.g. it arrives
pre-written as Markdown and re-splitting it into blocks is annoying), swapping
`HelpBlock.qml`'s `"text"` case for a `Text { textFormat: Text.MarkdownText }` is a
small, contained change — it doesn't affect `HelpContent.qml`'s shape, navigation, or
scrolling.

## Repeater delegate gotcha (already fixed, worth knowing about)

Every other `Repeater` in this codebase uses an inline anonymous delegate (`delegate:
Rectangle { ... }`, `delegate: Row { ... }`). `HelpPage.qml`'s nav list and
`HelpSection.qml`'s block list originally used **named** delegate types
(`delegate: HelpNavItem { ... }` / `delegate: HelpBlock { ... }`) reading the implicit
`modelData`/`index` context properties — this failed at runtime
(`ReferenceError: modelData is not defined`) because Repeater's implicit context
properties don't reliably reach AOT-compiled (`qmlcachegen`) named delegate types in
this Qt version. Fixed by wrapping each in an inline anonymous `Item` delegate that
declares `required property var modelData` / `required property int index` explicitly
and passes them down to the named component. If you add another `Repeater` over
`HelpContent`'s data anywhere, use the same wrapper pattern — see either fix site for
the exact shape.

## Layout / scrolling

- Two-pane `Row`: fixed-width (`220px`) nav panel + flexible content panel, both full
  height, matching the fixed-sidebar-width convention already used elsewhere.
- Content pane is a `Flickable` with `ScrollBar.vertical: ScrollBar { policy:
  ScrollBar.AsNeeded }` — the same pattern `DevicePage.qml`/`WizardStepConfigureDevice.qml`
  already use (this codebase doesn't use `QtQuick.Controls.ScrollView` directly).
  `contentHeight` is bound to the loaded section's `implicitHeight`, so arbitrarily long
  sections scroll fully regardless of window size.
- Nav selection swaps `currentSection` reactively; the `Loader`'s `sourceComponent` is
  set once (not re-evaluated per click) — only the bound `section` property inside it
  changes, so switching sections doesn't rebuild the delegate tree.

## Styling

Entirely `AppTheme.qml` tokens — no new colors/sizes introduced. Nav item selection
state visually matches `CustomTabButton.qml`'s existing language (accent tint at 12%
selected / 7% hover, same `radiusControl`). Note/warning blocks use
`accentSoft`/`accent` and `dangerSoft`/`danger` respectively — both already defined in
`AppTheme.qml`, unused elsewhere until now.

## Verified

- `cmake --build .` — clean.
- `QT_QPA_PLATFORM=offscreen` smoke run — zero QML errors/warnings, app launches and
  all existing pages still load (Help tab addition didn't disturb anything else).
- Not verified: on-screen visual appearance (no interactive display in this
  environment) — the check above confirms no binding/type errors, not that the layout
  looks correct pixel-for-pixel. Worth a quick visual pass in a normal dev environment
  before considering this fully done.

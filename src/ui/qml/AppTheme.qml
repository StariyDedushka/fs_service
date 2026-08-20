pragma Singleton
import QtQuick

// Central design-token source for the whole app (incl. the Setup Wizard, which reads
// these same tokens). macOS-inspired: light neutral surfaces, a single blue accent used
// sparingly for interactive/primary elements, subtle borders instead of heavy ones.
QtObject {
    readonly property color accent: "#0a7ee0"
    readonly property color accentDark: "#0868bd"
    readonly property color accentSoft: "#e8f2fd"

    readonly property color success: "#2fa84f"
    readonly property color successSoft: "#e6f7ea"

    readonly property color danger: "#e0433d"
    readonly property color dangerSoft: "#fbeae9"

    readonly property color surface: "#ffffff"
    readonly property color surfaceMuted: "#f5f5f7"
    // Alternate panel background (side panels, cards) — one step below surfaceMuted.
    readonly property color surfaceAlt: "#f0f1f3"
    readonly property color surfaceAltBorder: "#dcdee1"
    readonly property color border: "#dcdee1"

    // Idle fill for controls (BouncyButton, etc.) — deliberately a shade darker than
    // both surface and surfaceAlt so a button visibly pops whether it sits on a plain
    // page or inside a surfaceAlt panel, instead of blending into either.
    readonly property color controlIdle: "#d6d9dc"
    readonly property color controlIdleBorder: "#c3c6ca"

    readonly property color textPrimary: "#1d1d1f"
    readonly property color textSecondary: "#6e6e73"

    readonly property int radiusCard: 12
    readonly property int radiusControl: 8

    // Typography scale
    readonly property int fontPageTitle: 22
    readonly property int fontSectionTitle: 16
    readonly property int fontBody: 14
    readonly property int fontSecondary: 13
    readonly property int fontCaption: 12

    // Spacing scale
    readonly property int spacingXSmall: 4
    readonly property int spacingSmall: 8
    readonly property int spacingMedium: 16
    readonly property int spacingLarge: 24

    // Animation
    readonly property int animationFast: 120
    readonly property int animationNormal: 200
}

// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
pragma Singleton
import QtQuick

// Every colour and measurement the interface uses.
//
// A theme is one entry in `themes`: it sets the colours. Each value can also be
// overridden by the user (Settings > Appearance); overrides are kept per theme in
// `overrides`.
//
// Glass is separate from the colour theme: switch `glass` on and the panels of ANY
// theme become see-through, with the picture blurred behind them. How see-through,
// how blurred and so on is in `glassSettings` (one set for all themes).
//
// Value lookup order:  user override  ->  glass look (when on)  ->  the theme  ->  `defaults`.
QtObject {
    id: theme

    property string name: "graphite"
    property string accentName: "amber"
    property var overrides: ({})
    property bool glassStill: true      // Settings > Speed: glass backdrop waits while painting / moving
    // ---- workspace choices (Settings > General), kept in the settings file under workspace/
    property bool showLabels: false     // words under the toolbar buttons and the pucks
    property bool toolbarVertical: false
    property string clockColour: "red"  // red, blue, green, amber, white, theme
    readonly property var clockColours: ({
        "red":   { digits: "#ff3b30", glow: "#ff3b30", face: "#140606" },
        "blue":  { digits: "#36a3ff", glow: "#1e88ff", face: "#050c16" },
        "green": { digits: "#36e07a", glow: "#1fc760", face: "#04120a" },
        "amber": { digits: "#ffb020", glow: "#ff9800", face: "#151003" },
        "white": { digits: "#f4f6f8", glow: "#c9d3dd", face: "#0d0f12" }
    })
    readonly property int labelHeight: showLabels ? 13 : 0
    property var backdropSource: null   // the canvas item; glass panels blur what is behind them
    property bool glass: false          // see-through panels, whatever the colour theme
    property var glassSettings: ({})    // the user's glass adjustments: panelAlpha, controlAlpha, blur

    readonly property var themeOrder: ["graphite", "charcoal", "slate", "midnight", "paper", "chalk"]
    readonly property var themes: ({
        "graphite": { label: "Graphite", dark: true,  workspace: "#17181b", panel: "#292b30", header: "#212327",
                      field: "#1d1f23", hover: "#35383f", pressed: "#41454d", stroke: "#3d4047",
                      text: "#e6e8eb", textDim: "#969ca6" },
        "charcoal": { label: "Charcoal", dark: true,  workspace: "#0c0c0d", panel: "#1b1b1d", header: "#141415",
                      field: "#111112", hover: "#29292c", pressed: "#343438", stroke: "#303034",
                      text: "#e5e3e0", textDim: "#8f8c87", shadowAlpha: 0.7 },
        "slate":    { label: "Slate",    dark: true,  workspace: "#1e252d", panel: "#2e3844", header: "#262f3a",
                      field: "#222a34", hover: "#3a4655", pressed: "#465466", stroke: "#445162",
                      text: "#e8eef4", textDim: "#9babbb" },
        "paper":    { label: "Paper",    dark: false, workspace: "#b7b2a8", panel: "#f2efe8", header: "#e5e0d6",
                      field: "#fbfaf6", hover: "#e0dacd", pressed: "#d2cbbc", stroke: "#c9c2b4",
                      text: "#2b2824", textDim: "#746e63", shadowAlpha: 0.30, shadowColor: "#3a2f1c", highlight: 0.5 },
        "chalk":    { label: "Chalk",    dark: false, workspace: "#b4b8be", panel: "#f3f4f6", header: "#e4e7eb",
                      field: "#ffffff", hover: "#dfe3e8", pressed: "#d0d5dc", stroke: "#c7cdd5",
                      text: "#23272d", textDim: "#6a7280", shadowAlpha: 0.30, shadowColor: "#1a2433", highlight: 0.5 },
        "midnight": { label: "Midnight", dark: true,  workspace: "#14171c", panel: "#252c36", header: "#1b212a",
                      field: "#171c24", hover: "#323b47", pressed: "#3e4855", stroke: "#3d4653",
                      text: "#f5f7fa", textDim: "#aab4c0", shadowAlpha: 0.55 },
    })

    // used when a theme does not say otherwise
    readonly property var defaults: ({
        radius: 4,            // corner radius, pixels
        borderWidth: 1,       // outline width, pixels
        elevation: 8,         // height above the canvas: sets shadow size and offset
        shadowAlpha: 0.5,     // shadow strength, 0..1
        shadowColor: "#000000",
        highlight: 0.10       // light edge along the top of each panel, 0..1
    })

    // Glass, before the user adjusts it.
    readonly property var glassDefaults: ({
        panelAlpha: 0.62,     // how solid the panels are: lower = more see-through
        controlAlpha: 0.45,   // same, for text boxes / slider tracks / buttons
        blur: 0.75            // how strongly the picture behind a panel is blurred, 0..1
    })
    // What glass changes about a theme's colours: outlines and hover marks become thin
    // veils of white or black, because solid greys look wrong on a see-through panel.
    readonly property var glassLook: dark
        ? ({ hover: "#30ffffff", pressed: "#4affffff", stroke: "#46ffffff", elevation: 16, highlight: 0.55 })
        : ({ hover: "#22000000", pressed: "#38000000", stroke: "#8cffffff", elevation: 16, highlight: 0.9 })

    readonly property var accentOrder: ["amber", "vermilion", "ultramarine", "viridian", "magenta", "titanium"]
    readonly property var accents: ({
        "amber":       { label: "Amber",       onDark: "#f5a524", onLight: "#b06a00", inkDark: "#1c1403", inkLight: "#ffffff" },
        "vermilion":   { label: "Vermilion",   onDark: "#f0654f", onLight: "#c23a26", inkDark: "#1f0703", inkLight: "#ffffff" },
        "ultramarine": { label: "Ultramarine", onDark: "#6c93ff", onLight: "#2b55cf", inkDark: "#050d24", inkLight: "#ffffff" },
        "viridian":    { label: "Viridian",    onDark: "#3fc197", onLight: "#177a5a", inkDark: "#03170f", inkLight: "#ffffff" },
        "magenta":     { label: "Magenta",     onDark: "#e86aa6", onLight: "#ad3470", inkDark: "#22061a", inkLight: "#ffffff" },
        "titanium":    { label: "Titanium",    onDark: "#d9dde3", onLight: "#3a4049", inkDark: "#16181c", inkLight: "#ffffff" }
    })

    readonly property var t: themes[name] !== undefined ? themes[name] : themes["graphite"]
    readonly property var a: accents[accentName] !== undefined ? accents[accentName] : accents["amber"]
    readonly property bool dark: t.dark

    function has(key) { return overrides !== null && overrides[key] !== undefined && overrides[key] !== "" }
    function base(key) {
        if (has(key)) return overrides[key]
        if (glass && glassLook[key] !== undefined) return glassLook[key]
        return t[key] !== undefined ? t[key] : defaults[key]
    }
    function num(key, lo, hi) {
        var v = Number(base(key))
        if (isNaN(v)) v = Number(defaults[key])
        return Math.max(lo, Math.min(hi, v))
    }
    function glassHas(key) { return glassSettings !== null && glassSettings[key] !== undefined && glassSettings[key] !== "" }
    function glassNum(key, lo, hi) {
        var v = Number(glassHas(key) ? glassSettings[key] : glassDefaults[key])
        if (isNaN(v)) v = Number(glassDefaults[key])
        return Math.max(lo, Math.min(hi, v))
    }

    // ---- measurements --------------------------------------------------------
    readonly property int radius: Math.round(num("radius", 0, 16))
    readonly property real borderWidth: num("borderWidth", 0, 3)
    readonly property real panelAlpha: glass ? glassNum("panelAlpha", 0.15, 1) : 1
    readonly property real controlAlpha: glass ? glassNum("controlAlpha", 0.15, 1) : 1
    readonly property real blur: glass ? glassNum("blur", 0, 1) : 0
    readonly property real elevation: num("elevation", 0, 32)
    readonly property real shadowAlpha: num("shadowAlpha", 0, 1)
    readonly property real highlight: num("highlight", 0, 1)   // glass has a brighter edge unless this theme sets its own
    readonly property bool glassy: glass

    readonly property int button: 34
    readonly property int headerHeight: 26
    readonly property int gap: 8
    readonly property int fontSmall: 11
    readonly property int fontNormal: 12
    readonly property int fontTitle: 12

    // ---- colours as chosen (before any see-through is applied) -----------------
    readonly property color workspace: base("workspace")
    readonly property color panel: base("panel")
    readonly property color header: base("header")
    readonly property color fieldBase: base("field")
    readonly property color hover: base("hover")
    readonly property color pressed: base("pressed")
    readonly property color stroke: base("stroke")
    readonly property color text: base("text")
    // quiet text is lifted towards the main text colour on glass, where the background keeps changing
    readonly property color textDimBase: base("textDim")
    readonly property color textDim: (glass && !has("textDim"))
        ? Qt.rgba(textDimBase.r + (text.r - textDimBase.r) * 0.45, textDimBase.g + (text.g - textDimBase.g) * 0.45,
                  textDimBase.b + (text.b - textDimBase.b) * 0.45, 1)
        : textDimBase
    readonly property color shadowColor: base("shadowColor")
    readonly property bool customAccent: has("accent")
    readonly property color accent: customAccent ? overrides["accent"] : (dark ? a.onDark : a.onLight)
    readonly property color accentText: customAccent
        ? ((0.299 * accent.r + 0.587 * accent.g + 0.114 * accent.b) > 0.6 ? "#16181c" : "#ffffff")
        : (dark ? a.inkDark : a.inkLight)

    // ---- colours as painted -----------------------------------------------------
    readonly property color panelFill: Qt.rgba(panel.r, panel.g, panel.b, panel.a * panelAlpha)
    readonly property color popupFill: Qt.rgba(panel.r, panel.g, panel.b, panel.a * Math.max(panelAlpha, 0.93))
    readonly property color headerFill: Qt.rgba(header.r, header.g, header.b, header.a * (glassy ? 0.42 : 1))
    readonly property color field: Qt.rgba(fieldBase.r, fieldBase.g, fieldBase.b, fieldBase.a * controlAlpha)
    readonly property color panelAlt: field
    readonly property color accentSoft: Qt.rgba(accent.r, accent.g, accent.b, dark ? 0.17 : 0.14)
    readonly property color accentLine: Qt.rgba(accent.r, accent.g, accent.b, 0.55)
    readonly property color highlightLine: Qt.rgba(1, 1, 1, highlight * (dark ? 0.28 : 0.85))
    readonly property color success: dark ? "#43c56e" : "#238a4b"
    readonly property color danger: dark ? "#ff7a70" : "#c0392b"
}

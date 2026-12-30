// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
import QtQuick
import QtQuick.Window

Image {
    id: root
    property string name: ""
    property color tint: Theme.text
    property int size: 22

    width: size
    height: size
    sourceSize.width: Math.round(size * Math.max(1, Screen.devicePixelRatio))
    sourceSize.height: Math.round(size * Math.max(1, Screen.devicePixelRatio))
    source: name === "" ? "" : "image://icons/" + name + "/" + tint.toString().substring(1)
    smooth: true
    asynchronous: false
}

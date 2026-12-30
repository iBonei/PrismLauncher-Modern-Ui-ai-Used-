// SPDX-License-Identifier: GPL-3.0-only
import QtQuick

Image {
    property string glyph
    property color ink: "white"
    width: 19
    height: width
    sourceSize.width: 64
    sourceSize.height: 64
    readonly property var paths: ({
        home: "M3 10L12 3L21 10V21H15V14H9V21H3Z",
        library: "M3 3H10V10H3ZM14 3H21V10H14ZM3 14H10V21H3ZM14 14H21V21H14Z",
        compass: "M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12ZM16 8L14 14L8 16L10 10Z",
        plus: "M5 12H19M12 5V19", right: "M9 6L15 12L9 18", back: "M19 12H5M11 6L5 12L11 18",
        play: "M6 4L20 12L6 20Z", down: "M6 9L12 15L18 9",
        download: "M12 3V15M6 9L12 15L18 9M3 15V21H21V15",
        folder: "M2 5H9L12 8H22V20H2ZM2 11H22",
        sliders: "M3 7H8M12 7H21M3 17H13M17 17H21M8 4H12V10H8ZM13 14H17V20H13Z",
        more: "M4 11H6V13H4ZM11 11H13V13H11ZM18 11H20V13H18Z",
        user: "M16 8A4 4 0 1 1 8 8A4 4 0 1 1 16 8ZM4 21C4 12 20 12 20 21",
        box: "M12 2L22 7V17L12 22L2 17V7ZM2 7L12 12L22 7M12 12V22M7 4.5L17 9.5",
        layers: "M2 7L12 2L22 7L12 12ZM2 12L12 17L22 12M2 17L12 22L22 17",
        search: "M17 10A7 7 0 1 1 3 10A7 7 0 1 1 17 10ZM15 15L21 21",
        star: "M12 2L15 9L22 10L17 15L18 22L12 18L6 22L7 15L2 10L9 9Z",
        list: "M3 5H5M9 5H21M3 12H5M9 12H21M3 19H5M9 19H21",
        console: "M3 5L10 12L3 19M12 19H21",
        refresh: "M20 10A8 8 0 1 0 19 16M20 4V10H14",
        world: "M22 12A10 10 0 1 1 2 12A10 10 0 1 1 22 12ZM2 12H22M12 2C6 7 6 17 12 22C18 17 18 7 12 2",
        picture: "M3 4H21V20H3ZM3 16L8 11L13 16L16 13L21 18M14 8H16V10H14Z"
    })
    source: glyph ? "data:image/svg+xml," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24"><path fill="'+(glyph==="play"?ink:"none")+'" stroke="'+ink+'" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" d="'+paths[glyph]+'"/></svg>') : ""
}

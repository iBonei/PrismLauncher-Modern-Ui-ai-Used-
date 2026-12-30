// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: app
    color: "#101115"
    width: 1100; height: 720
    signal command(string verb, string arg)
    property string route: "home"
    property string selectedKey: ""
    property string accountName: ""
    property var items: []
    property var prefs: ({})
    property var versions: []
    property var packs: []
    property bool searching: false
    property bool searchError: false
    property bool loadingVersions: false
    property string customName: ""
    property string chosen: ""
    property string query: ""
    property string collection: "All"
    property bool grid: true
    property int order: 0
    readonly property color accent: "#bbf57d"
    readonly property color muted: "#a3a7b1"
    readonly property bool narrow: width < 930
    readonly property int gap: narrow ? 22 : 32
    readonly property var recent: Array.from(items).sort((a,b)=>b.last-a.last)
    readonly property var active: items.find(x=>x.key===selectedKey) || recent[0] || null
    readonly property var shown: Array.from(items).filter(x=>
        (collection==="All" || (collection==="Pinned" ? x.pinned : x.running)) &&
        (x.name+" "+x.group+" "+x.version).toLowerCase().includes(query.toLowerCase().trim())
    ).sort((a,b)=>Number(b.pinned)-Number(a.pinned) || (order===0?b.last-a.last:order===1?a.name.localeCompare(b.name):b.seconds-a.seconds))
    function searchPacks(term) {
        searching=true
        searchError=false
        command("search",term)
    }
    function go(next) {
        if (next==="discover" && !packs.length && !searching) searchPacks("")
        if (next==="create" && !versions.length && !loadingVersions) {
            loadingVersions=true
            command("versions","")
        }
        if (next==="library") { query=""; collection="All" }
        route=next
    }
    function manage(card) {
        command("select",card.key)
        route="instance"
    }
    function play(card) { command(card.running?"console":"play",card.key) }
    onItemsChanged: if (!items.length && route==="instance") route="library"
    onVersionsChanged: if (!chosen && versions.length) chosen=(versions.find(x=>x.kind==="release")||versions[0]).name
    Shortcut { sequence: "Ctrl+F"; onActivated: { if (app.route!=="discover") app.go("library"); Qt.callLater(()=>body.item.focusSearch()) } }
    Shortcut { sequence: "Escape"; onActivated: app.go(app.route==="instance"?"library":"home") }

    component Label: Text {
        color: "#f5f6fa"
        textFormat: Text.PlainText
        font.pixelSize: 14
        font.family: Qt.platform.os==="windows"?"Segoe UI":"sans-serif"
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    component Hit: MouseArea {
        property string caption
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        activeFocusOnTab: enabled
        Accessible.role: Accessible.Button
        Accessible.name: caption
        Accessible.onPressAction: clicked(null)
        Keys.onReturnPressed: clicked(null)
        Keys.onSpacePressed: clicked(null)
    }
    component Button: Hit {
        id: btn
        property string label: ""
        property string symbol: ""
        property bool primary: false
        property bool flat: false
        property bool selected: false
        property bool left: false
        caption: label
        width: label ? inner.width+30 : 38
        height: 38
        opacity: enabled?1:0.45
        Rectangle {
            anchors.fill: parent; radius: 9
            color: btn.pressed?"#41464d":btn.primary?(btn.containsMouse?"#d1ffa0":app.accent):btn.selected?"#253025":btn.containsMouse?"#2b2e37":btn.flat?"transparent":"#21232a"
            border.color: btn.activeFocus ? app.accent : "transparent"
            Behavior on color { ColorAnimation { duration: 115 } }
        }
        Row {
            id: inner
            x: btn.left?14:(parent.width-width)/2
            anchors.verticalCenter: parent.verticalCenter
            spacing: 9
            Glyph { anchors.verticalCenter: parent.verticalCenter; visible: !!btn.symbol; glyph: btn.symbol; width: 17; ink: textLabel.color }
            Label {
                id: textLabel
                visible: !!btn.label
                text: btn.label
                color: btn.primary?"#162411":btn.selected?app.accent:btn.flat&&!btn.containsMouse?"#a9acb6":"#f6f7fa"
                font.weight: Font.DemiBold
            }
        }
    }
    component Field: Rectangle {
        id: field
        property alias value: input.text
        property string hint
        property string symbol: "search"
        signal accepted()
        function focusInput() { input.forceActiveFocus(); input.selectAll() }
        height: 43; radius: 10
        color: "#1b1d23"; border.color: input.activeFocus?app.accent:"#30323b"
        Glyph { x: 14; anchors.verticalCenter: parent.verticalCenter; glyph: field.symbol; ink: app.muted; width: 17 }
        Label { x: 42; width: parent.width-54; height: parent.height; text: field.hint; color: "#9297a3"; visible: !input.text }
        TextInput {
            id: input; x: 42; width: parent.width-54; anchors.verticalCenter: parent.verticalCenter
            font.pixelSize: 14; color: "white"; clip: true; maximumLength: 128
            selectionColor: "#405a32"; activeFocusOnTab: true
            onAccepted: field.accepted()
        }
    }
    component Tile: Hit {
        id: tile
        property string title
        property string sub
        property string symbol
        property string art: ""
        property color tint: app.accent
        property bool stacked: false
        caption: title
        height: stacked?134:76
        Rectangle {
            anchors.fill: parent; radius: 14; color: tile.containsMouse?"#252831":"#1a1c22"
            border.color: tile.activeFocus?app.accent:tile.containsMouse?"#464a53":"#2a2c33"
            Behavior on color { ColorAnimation { duration: 120 } }
        }
        Rectangle {
            x: 16; y: tile.stacked?15:(parent.height-height)/2; width: 40; height: 40
            color: Qt.alpha(tile.tint,0.11); radius: 11
            Glyph { anchors.centerIn: parent; glyph: tile.symbol; ink: tile.tint; width: 21; visible: artImage.status!==Image.Ready }
            Image { id: artImage; anchors.centerIn: parent; width: 35; height: 35; source: tile.art; fillMode: Image.PreserveAspectFit; cache: false }
        }
        Column {
            x: tile.stacked?16:70; y: tile.stacked?66:(parent.height-height)/2
            width: parent.width-x-(tile.stacked?12:38); spacing: 4
            Label { text: tile.title; width: parent.width; font.pixelSize: 15; font.weight: Font.DemiBold }
            Label { text: tile.sub; width: parent.width; font.pixelSize: 13; color: app.muted }
        }
        Glyph { x: parent.width-32; y: tile.stacked?22:(parent.height-height)/2; glyph: "right"; ink: tile.containsMouse?app.accent:"#848892"; width: 16 }
    }

    Rectangle {
        id: rail
        width: app.narrow?76:196; height: parent.height; color: "#16171c"
        Rectangle { x: parent.width-1; height: parent.height; width: 1; color: "#25262c" }
        Image { x: app.narrow?20:24; y: 24; width: 36; height: 36; source: "Mark.svg"; sourceSize: Qt.size(96,96) }
        Label { x: 70; y: 22; height: 38; text: "Grove"; font.pixelSize: 24; font.bold: true; font.letterSpacing: -1; visible: !app.narrow }
        component Nav: Button {
            required property string page
            property string name
            x: 13; width: rail.width-26; height: 44
            flat: true; left: !app.narrow
            label: app.narrow?"":name
            caption: name
            selected: app.route===page || (page==="library"&&app.route==="instance")
            onClicked: page==="tools"?app.command("tools",""):app.go(page)
        }
        Column {
            y: 100; spacing: 5
            Nav { name:"Home"; page:"home"; symbol:"home" }
            Nav { name:"Library"; page:"library"; symbol:"library" }
            Nav { name:"Discover"; page:"discover"; symbol:"compass" }
            Nav { name:"New instance"; page:"create"; symbol:"plus" }
        }
        Column {
            anchors.bottom: parent.bottom; anchors.bottomMargin: 14; spacing: 6
            Nav { name:"Tools"; page:"tools"; symbol:"more" }
            Nav { name:"Settings"; page:"settings"; symbol:"sliders" }
            Rectangle { x: 16; width: rail.width-32; height: 1; color: "#31323a" }
            Hit {
                x: 12; width: rail.width-24; height: 55; caption: app.accountName||"Sign in"
                onClicked: app.command(app.accountName?"profiles":"accounts","")
                Rectangle { anchors.fill: parent; color: parent.containsMouse?"#24262c":"transparent"; radius: 10 }
                Rectangle {
                    x: 9; y: 11; width: 34; height: 34; radius: 17; color: "#34363e"
                    Glyph { anchors.centerIn: parent; glyph:"user"; visible: !app.accountName }
                    Label { anchors.centerIn: parent; text: app.accountName.slice(0,1).toUpperCase(); font.bold: true }
                }
                Column {
                    visible: !app.narrow; x: 54; y: 8
                    Label { width: 110; text: app.accountName||"Sign in"; font.weight: Font.DemiBold }
                    Label { text: "Minecraft account"; font.pixelSize: 12; color: app.muted }
                }
            }
        }
    }
    Item {
        id: main
        x: rail.width+app.gap; width: app.width-x-app.gap; height: parent.height
        Label {
            y: 20; height: 43; font.pixelSize: 27; font.bold: true; font.letterSpacing: -0.6
            text: ({home:"Home",library:"Library",discover:"Discover modpacks",instance:"Instance",settings:"Settings",create:"New instance"})[app.route]||""
        }
        Button {
            y: 23; anchors.right: parent.right
            symbol: app.route==="instance"?"back":app.route==="create"?"layers":app.route==="settings"?"sliders":app.route==="discover"?"compass":"plus"
            label: ({instance:"Library",create:"Mod loaders & more",settings:"Advanced",discover:"Other sources"})[app.route]||"New instance"
            onClicked: {
                if (app.route==="instance") app.go("library")
                else if (app.route==="settings") app.command("settings","")
                else if (app.route==="create"||app.route==="discover") app.command("source","vanilla")
                else app.go("create")
            }
        }
        Loader {
            id: body
            y: 82; height: parent.height-y-16; width: parent.width
            sourceComponent: ({home:homePage,library:libraryPage,create:createPage,discover:discoverPage,instance:instancePage,settings:settingsPage})[app.route] || homePage
        }
    }
    component Banner: Rectangle {
        id: banner
        property var card
        color: "#182738"
        radius: 16
        Image {
            id: scene
            anchors.fill: parent
            source: "valley.jpg"
            fillMode: Image.PreserveAspectCrop
            clip: true
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#d6071018" }
                GradientStop { position: 0.48; color: "#79071018" }
                GradientStop { position: 0.78; color: "#00071018" }
            }
        }
        // Mask only the four outside corners without a shader dependency.
        Rectangle { anchors.fill: parent; anchors.margins: -8; radius: 24; color: "transparent"; border.width: 8; border.color: app.color }
        Column {
            x: 30; width: parent.width*0.64; anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Label { text: banner.card?(banner.card.running?"IN GAME":"CONTINUE PLAYING"):"JAVA EDITION"; color: app.accent; font.pixelSize: 11; font.bold:true; font.letterSpacing: 2 }
            Label { text: banner.card?banner.card.name:"Minecraft"; font.pixelSize: app.narrow?34:42; font.bold:true; width: parent.width; font.letterSpacing: -1.3 }
            Label { text: banner.card?[banner.card.version,banner.card.played?banner.card.played+" played":""].filter(Boolean).join("   /   "):"Choose a version to get started."; width: parent.width; color: "#d6dce5" }
            Item { height: banner.height>235?15:3; width: 1 }
            Row {
                spacing: 9
                Button {
                    height: 43; primary: true
                    symbol: banner.card?(banner.card.running?"console":"play"):"plus"
                    label: banner.card?(banner.card.running?"Console":"Play"):"Create instance"
                    enabled: !banner.card || banner.card.running || banner.card.playable
                    onClicked: banner.card?app.play(banner.card):app.go("create")
                }
                Button {
                    visible: !!banner.card; height: 43; label: app.route==="instance"?"Options":"Manage"; symbol:"sliders"
                    onClicked: app.route==="instance"?app.command("options",banner.card.key):app.manage(banner.card)
                }
            }
        }
    }
    component Games: GridView {
        id: games
        property bool tiles: false
        clip: true; boundsBehavior: Flickable.StopAtBounds
        cellWidth: width/(tiles?Math.max(2,Math.floor(width/212)):1)
        cellHeight: tiles?145:84
        delegate: Item {
            id: game
            required property var modelData
            width: games.cellWidth; height: games.cellHeight
            Tile {
                width: parent.width-(games.tiles?10:0); stacked: games.tiles
                title: game.modelData.name
                sub: [game.modelData.running?"Running":"",game.modelData.version,game.modelData.group,game.modelData.date].filter(Boolean).join("  ·  ")
                symbol: "box"; art: game.modelData.icon
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: mouse=>{
                    if (mouse && mouse.button===Qt.RightButton) app.command("options",game.modelData.key)
                    else app.manage(game.modelData)
                }
            }
            Row {
                x: parent.width-width-(games.tiles?20:9); y: games.tiles?14:19; spacing: 5
                Rectangle {
                    width: buttons.width; height: 40; color: "#1a1c22"; radius: 10
                    Row {
                        id: buttons
                        Button { symbol:"star"; flat:true; selected:game.modelData.pinned; caption:"Pin instance"; onClicked:app.command("pin",game.modelData.key) }
                        Button { symbol:game.modelData.running?"console":"play"; primary:true; caption:"Play or open console"; enabled: game.modelData.running||game.modelData.playable; onClicked:app.play(game.modelData) }
                    }
                }
            }
        }
    }
    Component {
        id: homePage
        Item {
            id: home
            readonly property var latest: app.recent.find(x=>x.running) || app.recent[0] || null
            Banner { id: cover; width: parent.width; height: Math.min(360,Math.max(196,parent.height*0.49)); card: home.latest }
            Label {
                id: headline
                y: cover.height+22; text: home.latest?"Recently added or played":"Quick start"; font.pixelSize: 19; font.weight: Font.DemiBold
            }
            Button { anchors.right: parent.right; y: headline.y-5; label:"View library"; symbol:"library"; flat:true; visible: !!home.latest; onClicked:app.go("library") }
            Games { y: headline.y+41; width: parent.width; height: parent.height-y; model: app.recent; visible: !!home.latest }
            Row {
                y: headline.y+40; width: parent.width; spacing: 12; visible: !home.latest
                Tile { width: (parent.width-24)/3; stacked:true; title:"Modpacks"; sub:"Browse Modrinth"; symbol:"compass"; tint:"#8dbdff"; onClicked: app.go("discover") }
                Tile { width: (parent.width-24)/3; stacked:true; title:"Mod loaders"; sub:"Fabric, Forge and more"; symbol:"layers"; tint:"#ffb783"; onClicked: app.command("source","vanilla") }
                Tile { width: (parent.width-24)/3; stacked:true; title:"Import"; sub:"From a file or URL"; symbol:"download"; onClicked: app.command("source","import") }
            }
            Tile {
                visible: !home.latest && y+height<=parent.height
                y: headline.y+190; width: parent.width; symbol: app.accountName?"folder":"user"; tint:"#bbc5d9"
                title: app.accountName?"Open instances folder":"Connect your Minecraft account"
                sub: app.accountName?"View local files":"Sign in with Microsoft to play"
                onClicked: app.command(app.accountName?"folderRoot":"accounts","")
            }
        }
    }
    Component {
        id: libraryPage
        Item {
            function focusSearch() { search.focusInput() }
            Field { id: search; width: parent.width; hint:"Find a name, group, version or loader"; value: app.query; onValueChanged:app.query=value }
            Row {
                y: 56; spacing: 4
                Repeater {
                    model:["All","Pinned","Running"]
                    Button { required property string modelData; label:modelData; selected:app.collection===label; flat:true; onClicked:app.collection=label }
                }
            }
            Row {
                anchors.right:parent.right; y:56; spacing:6
                Button { label:["Recent","Name","Playtime"][app.order]; symbol:"down"; onClicked:app.order=(app.order+1)%3 }
                Button { symbol:app.grid?"list":"library"; caption:"Toggle layout"; onClicked:app.grid=!app.grid }
                Button { symbol:"refresh"; caption:"Refresh"; onClicked:app.command("refresh","") }
            }
            Games { y:110; height:parent.height-y; width:parent.width; model:app.shown; tiles:app.grid }
            Column {
                anchors.centerIn: parent; spacing:15; visible:!app.shown.length
                Label { text:app.items.length?"No matching instances":"Start your library"; font.pixelSize:22; font.bold:true }
                Button { anchors.horizontalCenter:parent.horizontalCenter; primary:true; label:app.items.length?"Clear filters":"Create instance"; onClicked:{ if(app.items.length){search.value="";app.collection="All"}else app.go("create") } }
            }
        }
    }
    Component {
        id: createPage
        Item {
            id: wizard
            property bool snapshots: false
            Field { width:parent.width; symbol:"box"; hint:"Instance name (defaults to version)"; value:app.customName; onValueChanged:app.customName=value }
            Field { id: filter; y:54; width:parent.width-250; hint:"Search versions" }
            Row {
                y:56; anchors.right:parent.right; spacing:5
                Button { label:"Releases"; selected:!wizard.snapshots; onClicked:wizard.snapshots=false }
                Button { label:"Snapshots"; selected:wizard.snapshots; onClicked:wizard.snapshots=true }
            }
            ListView {
                id: versionsView; y:110; width:parent.width; height:parent.height-y-65; clip:true
                model: app.versions.filter(x=>x.kind===(wizard.snapshots?"snapshot":"release")&&x.name.toLowerCase().includes(filter.value.toLowerCase()))
                delegate: Button {
                    required property var modelData
                    width:versionsView.width-4; height:44; label:modelData.name; symbol:"box"; flat:true; left:true
                    selected: app.chosen===label
                    onClicked:app.chosen=label
                }
                Button {
                    visible: !versionsView.count; anchors.centerIn:parent
                    label:app.loadingVersions?"Loading versions…":app.versions.length?"No matches · Clear search":"Couldn’t load versions · Retry"
                    enabled:!app.loadingVersions
                    onClicked: { if(app.versions.length) filter.value=""; else app.go("create") }
                }
            }
            Button { anchors.bottom:parent.bottom; symbol:"download"; label:"Import file or URL"; onClicked:app.command("source","import") }
            Button {
                anchors.right:parent.right; anchors.bottom:parent.bottom; primary:true; symbol:"plus"
                enabled: versionsView.model.some(x=>x.name===app.chosen)
                label:enabled?"Create "+app.chosen:"Select a version"
                onClicked:app.command("create",app.chosen)
            }
        }
    }
    Component {
        id: discoverPage
        Item {
            function focusSearch(){ term.focusInput() }
            Field { id:term; width:parent.width-100; hint:"Search Modrinth modpacks"; onAccepted:app.searchPacks(value) }
            Button { anchors.right:parent.right; height:43; width:90; label:"Search"; primary:true; onClicked:app.searchPacks(term.value) }
            Label { y:58; text:app.searching?"Searching Modrinth…":app.searchError?"Modrinth is unavailable. Try again or use Other sources.":app.packs.length?"Modrinth   /   Most downloaded":"No packs found"; color:app.muted }
            ListView {
                id: results; width:parent.width; y:92; height:parent.height-y; spacing:10; clip:true
                model:app.packs
                delegate: Tile {
                    required property var modelData
                    title:modelData.title; sub:modelData.description||""; art:modelData.icon_url||""; symbol:"box"; width:results.width
                    onClicked:app.command("pack",modelData.project_id)
                }
            }
        }
    }
    Component {
        id: instancePage
        Flickable {
            id: detail; clip:true; contentHeight:controlGrid.y+controlGrid.height+12; boundsBehavior:Flickable.StopAtBounds
            Banner { id: gameHero; width:parent.width; height:212; card:app.active }
            Row {
                y:226; spacing:6
                Button { symbol:"folder"; label:"Folder"; onClicked:app.command("folder",app.selectedKey) }
                Button { symbol:"star"; label:app.active&&app.active.pinned?"Unpin":"Pin"; onClicked:app.command("pin",app.selectedKey) }
                Button { label:"Rename"; onClicked:app.command("rename",app.selectedKey) }
                Button { label:"Change icon"; onClicked:app.command("icon",app.selectedKey) }
            }
            Grid {
                id:controlGrid; y:280; width:detail.width; columns:2; spacing:10
                Repeater {
                    model:[["Mods","Install or update mods","layers","mods"],["Worlds","Manage local saves","world","worlds"],["Versions","Minecraft and mod loaders","box","version"],["Settings","Java, memory and launch","sliders","settingsPage"],["Resource packs","Textures and sounds","picture","resourcepacks"],["Shaders","Lighting and effects","layers","shaderpacks"],["Screenshots","Open gallery","picture","screenshots"],["Console","View game logs","console","console"]]
                    Tile {
                        required property var modelData
                        width:(controlGrid.width-10)/2; title:modelData[0]; sub:modelData[1]; symbol:modelData[2]
                        enabled:app.active && (app.active.editable||modelData[3]==="console")
                        opacity:enabled?1:0.5
                        onClicked:app.command(modelData[3],app.selectedKey)
                    }
                }
            }
        }
    }
    Component {
        id:settingsPage
        Flickable {
            id:settings; clip:true; contentHeight:options.height+12; boundsBehavior:Flickable.StopAtBounds
            Column {
                id:options; spacing:10; width:settings.width
                Tile { title:app.accountName||"Sign in"; sub:"Manage Minecraft accounts"; width:parent.width; symbol:"user"; onClicked:app.command("accounts","") }
                Repeater {
                    model:[["LaunchMaximized","Start Minecraft maximized"],["ShowConsole","Open console on launch"],["ShowConsoleOnError","Show console on error"],["ShowGameTime","Display playtime"],["EditInstanceOnDoubleClick","Edit on double-click in Classic"]]
                    Hit {
                        id: setting
                        required property var modelData
                        readonly property bool checked:!!app.prefs[modelData[0]]
                        width:options.width; height:56; caption:modelData[1]; onClicked:app.command("pref",modelData[0])
                        Rectangle { anchors.fill:parent; radius:10; color:setting.containsMouse?"#262932":"#1a1c22"; border.color:setting.activeFocus?app.accent:"transparent" }
                        Label { x:18; height:parent.height; text:setting.modelData[1] }
                        Rectangle {
                            x:parent.width-64; y:16; width:44; height:24; radius:12; color:setting.checked?app.accent:"#42454f"
                            Rectangle { x:setting.checked?23:3; y:3; width:18; height:18; radius:9; color:setting.checked?"#172318":"#d8d9df"; Behavior on x { NumberAnimation { duration:120 } } }
                        }
                    }
                }
                Tile { width:parent.width; title:"Classic mode"; sub:"Return to Prism’s full interface    ·    Ctrl+Shift+L"; symbol:"library"; onClicked:app.command("classic","") }
                Label { text:"Grove    /    Unofficial fork of Prism Launcher 12.0.0"; font.pixelSize:12; color:app.muted }
            }
        }
    }
}

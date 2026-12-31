// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: app
    color: "#101115"
    width: 1100; height: 720
    signal command(string verb, string arg)
    property string route: "home"
    property var profiles: []
    property bool supportsMS: true
    property bool supportsCF: true
    property var toolsList: []
    property var optionList: []
    property string loaderName: "Vanilla"
    property string buildName: ""
    property var builds: []
    property bool loadingBuilds: false
    property var directories: []
    property string destination: ""
    property string groupName: ""
    property bool useTemplate: false
    property string creationError: ""
    property string importError: ""
    property string importName: ""
    property string importPath: ""
    property string sourceOrigin: "create"
    function loadBuilds(force) {
        creationError=""
        builds=[]
        buildName=""
        loadingBuilds=loaderName!=="Vanilla" && chosen!==""
        if (loadingBuilds) command("loaders",force?"retry":"")
    }
    onChosenChanged: loadBuilds(false)
    onLoaderNameChanged: loadBuilds(false)
    function createWithLoader() {
        go("create")
        if (loaderName==="Vanilla") loaderName="Fabric"
    }
    function openSources() {
        sourceOrigin=route
        go("sources")
    }

    property string selectedKey: ""
    property string accountName: ""
    property var items: []
    property var prefs: ({})
    property var versions: []
    property var packs: []
    property bool searching: false
    property string category:"modpack"
    property bool curse:false
    property string target:""
    property string catalogTerm:""
    property string diagnosis:""
    property var downloads:[]
    property int pending:0
    property bool chrome:false
    property string wallpaper:""
    property bool updateReady:false
    property string updateText:""
    readonly property int topInset:chrome?34:0
    readonly property bool dense:!!prefs.GroveCompact || height<590
    readonly property bool smallRail:narrow||!!prefs.GroveRail
    readonly property bool reduced:!!prefs.GroveMotionOff
    Image { anchors.fill:parent; visible:!!app.wallpaper; asynchronous:true; source:app.wallpaper; fillMode:Image.PreserveAspectCrop; smooth:true; opacity:1-Number(app.prefs.GroveDim??75)/100 }
    Rectangle {
        visible:app.chrome; width:parent.width; height:app.topInset; color:"#131419"
        Label { x:18; height:parent.height; text:"Grove    /    "+(app.route==="instance"&&app.active?app.active.name:heading.text); width:parent.width-185; color:app.muted; font.pixelSize:12 }
        Row {
            anchors.right:parent.right
            Repeater {
                model:[["min","Minimize","−"],["max","Maximize or restore","□"],["close","Close","×"]]
                Hit {
                    id:win; required property var modelData
                    width:48; height:34; caption:modelData[1]; onClicked:app.command("window",modelData[0])
                    Rectangle { anchors.fill:parent; color:win.containsMouse?(win.modelData[0]==="close"?"#ba3446":"#30343d"):"transparent" }
                    Label { anchors.centerIn:parent; text:win.modelData[2]; font.pixelSize:18 }
                }
            }
        }
    }
    property bool searchError: false
    property bool loadingVersions: false
    property string customName: ""
    property string chosen: ""
    property string query: ""
    property string collection: "All"
    property int layoutMode: 0
    property string editorTab: "overview"
    property var entries: []
    property var liveLog: null
    property int ramLimit: 16384
    property string notice: ""
    onNoticeChanged: dismiss.restart()
    function loadEditor() {
        command("editor","")
        if(editorTab==="console" && selectedKey) { diagnosis=""; command("diagnose",selectedKey) }
    }
    onEditorTabChanged: if (route==="instance") loadEditor()
    property bool editorOpen: route==="instance"
    onEditorOpenChanged: if(editorOpen) loadEditor(); else command("editor","")
    Timer { id:dismiss; interval:3400; onTriggered:app.notice="" }
    Rectangle {
        z:10; anchors.horizontalCenter:parent.horizontalCenter; anchors.bottom:parent.bottom; anchors.bottomMargin:20
        width:Math.min(parent.width-50,message.implicitWidth+36); height:message.height+26
        radius:12; color:"#283429"; border.color:"#486044"; opacity:app.notice?1:0
        Behavior on opacity { NumberAnimation { duration:app.reduced?0:125 } }
        Label { id:message; anchors.centerIn:parent; width:parent.width-36; text:app.notice; wrapMode:Text.Wrap; color:app.accent }
    }
    property int order: 0
    readonly property color accent: prefs.GroveAccent||"#bbf57d"
    readonly property color muted: "#a3a7b1"
    readonly property bool narrow: width < 930
    readonly property int gap: dense?16:narrow?22:32
    readonly property var recent: Array.from(items).sort((a,b)=>b.last-a.last)
    readonly property var active: items.find(x=>x.key===selectedKey) || recent[0] || null
    readonly property var shown: Array.from(items).filter(x=>
        (collection==="All" || (collection==="Pinned" ? x.pinned : x.running)) &&
        (x.name+" "+x.group+" "+x.version).toLowerCase().includes(query.toLowerCase().trim())
    ).sort((a,b)=>Number(b.pinned)-Number(a.pinned) || (order===0?b.last-a.last:order===1?a.name.localeCompare(b.name):b.seconds-a.seconds))
    function searchPacks(term) {
        catalogTerm=term
        searching=true
        packs=[]
        searchError=false
        command("search",term)
    }
    function go(next) {
        if (next==="tools") command("tools","")
        if (next==="discover") {
            if (!target && active) target=active.key
            searchPacks(catalogTerm)
        }
        if (next==="create" && !versions.length && !loadingVersions) {
            loadingVersions=true
            command("versions","")
        }
        if (next==="library") { query=""; collection="All" }
        route=next
    }
    function manage(card, tab) {
        command("select",card.key)
        selectedKey=card.key
        editorTab=tab||"overview"
        route="instance"
    }
    function play(card) {
        if (card.running) manage(card,"console")
        else { notice="Starting "+card.name+"…"; command("play",card.key) }
    }
    onItemsChanged: if (!items.length && (route==="instance"||route==="options")) route="library"
    onVersionsChanged: if (!chosen && versions.length) chosen=(versions.find(x=>x.kind==="release")||versions[0]).name
    Shortcut { sequence: "Ctrl+K"; onActivated: { app.go("library"); Qt.callLater(()=>body.item.focusSearch()) } }
    Shortcut { sequence: "Ctrl+F"; onActivated: { if (app.route!=="discover") app.go("library"); Qt.callLater(()=>body.item.focusSearch()) } }
    Shortcut { sequence: "Escape"; onActivated: if(context.card) context.card=null; else app.go(app.route==="instance"?"library":"home") }
    MouseArea {
        id:context; property var card:null
        anchors.fill:parent; z:8; visible:!!card; acceptedButtons:Qt.AllButtons
        onClicked:card=null
        function show(item,pt) {
            menu.x=Math.min(app.width-menu.width-8,pt.x)
            menu.y=Math.min(app.height-menu.height-8,pt.y)
            card=item
        }
        Rectangle {
            id:menu; width:230; height:actions.height+16; radius:13; color:"#202229"; border.color:"#383d48"
            Column {
                id:actions; x:8; y:8; spacing:2
                Label { width:200; x:10; height:32; color:app.muted; text:context.card?context.card.name:"" }
                Repeater {
                    model:[["Manage","sliders","overview"],["Mods","layers","mods"],["Artwork","picture","art"],["Open folder","folder","folder"],["All actions","more","options"]]
                    Button {
                        required property var modelData
                        width:214; height:35; flat:true; alignStart:true; label:modelData[0]; symbol:modelData[1]
                        onClicked:{
                            const card=context.card; context.card=null
                            if(modelData[2]==="overview" || modelData[2]==="mods") app.manage(card,modelData[2])
                            else app.command(modelData[2],card.key)
                        }
                    }
                }
            }
        }
    }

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
        property bool alignStart: false
        scale: pressed?0.96:1
        Behavior on scale { NumberAnimation { duration:app.reduced?0:90; easing.type:Easing.OutCubic } }
        caption: label
        width: label ? inner.width+30 : 38
        height: 38
        opacity: enabled?1:0.45
        Rectangle {
            anchors.fill: parent; radius: 9
            color: btn.pressed?"#41464d":btn.primary?(btn.containsMouse?"#d1ffa0":app.accent):btn.selected?"#253025":btn.containsMouse?"#2b2e37":btn.flat?"transparent":"#21232a"
            border.color: btn.activeFocus ? app.accent : "transparent"
            Behavior on color { ColorAnimation { duration:app.reduced?0:115 } }
        }
        Row {
            id: inner
            x: btn.alignStart?14:(parent.width-width)/2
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
        property alias maxChars: input.maximumLength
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
        property string cover: ""
        property bool detailed: false
        property bool gameTile: false
        property bool gallery: false
        property color tint: app.accent
        property bool stacked: false
        caption: title
        height: gallery?188:stacked?134:gameTile&&app.dense?62:76
        Rectangle {
            anchors.fill: parent; radius: 14; color: tile.containsMouse?"#252831":"#1a1c22"
            border.color: tile.activeFocus?app.accent:tile.containsMouse?"#464a53":"#2a2c33"
            Behavior on color { ColorAnimation { duration:app.reduced?0:120 } }
        }
        Rectangle {
            visible: !tile.cover
            x: 16; y: tile.gallery?40:tile.stacked?15:(parent.height-height)/2; width: 40; height: 40
            color: Qt.alpha(tile.tint,0.11); radius: 11
            Glyph { anchors.centerIn: parent; glyph: tile.symbol; ink: tile.tint; width: 21; visible: artImage.status!==Image.Ready }
            Image { id: artImage; anchors.centerIn: parent; width: 35; height: 35; source: tile.art; fillMode: Image.PreserveAspectFit; cache: false }
        }
        Image {
            x: 10; y: tile.gameTile&&app.dense&&!tile.stacked?1:8; width: tile.stacked?parent.width-20:tile.detailed?116:66; height:tile.gallery?109:tile.stacked?55:60
            source:tile.cover; asynchronous:true; sourceSize.width:480; clip:true
            fillMode:implicitWidth>implicitHeight*1.3?Image.PreserveAspectCrop:Image.PreserveAspectFit
            horizontalAlignment:Image.AlignLeft
            opacity:status===Image.Ready?1:0
            Behavior on opacity { NumberAnimation { duration:app.reduced?0:140 } }
        }
        Column {
            x: tile.stacked?16:tile.cover?(tile.detailed?140:88):70; y: tile.gallery?126:tile.stacked?66:(parent.height-height)/2
            width: parent.width-x-(tile.stacked?12:tile.gameTile?104:38); spacing: 4
            Label { text: tile.title; width: parent.width; font.pixelSize: 15; font.weight: Font.DemiBold }
            Label { text: tile.sub; width: parent.width; font.pixelSize: 13; color: app.muted }
        }
        Glyph { visible:!tile.gameTile; x: parent.width-32; y: tile.stacked?22:(parent.height-height)/2; glyph: "right"; ink: tile.containsMouse?app.accent:"#848892"; width: 16 }
    }

    component Nav: Button {
        required property string page
        property string name
        x: 13; width: rail.width-26; height: app.dense?36:44
        flat: true; alignStart: !app.smallRail
        label: app.smallRail?"":name
        caption: name
        selected: app.route===page || (page==="library"&&app.route==="instance")
        onClicked: app.go(page)
    }
    Rectangle {
        id: rail; y:app.topInset
        width: app.smallRail?76:196; height: parent.height-y; color: "#16171c"
        Rectangle { x: parent.width-1; height: parent.height; width: 1; color: "#25262c" }
        Image { x: app.smallRail?20:24; y: 24; width: 36; height: 36; source: "Mark.svg"; sourceSize: Qt.size(96,96) }
        Label { x: 70; y: 22; height: 38; text: "Grove"; font.pixelSize: 24; font.bold: true; font.letterSpacing: -1; visible: !app.smallRail }
        Column {
            y: app.dense?72:88; spacing: 4
            Nav { name:"Home"; page:"home"; symbol:"home" }
            Nav { name:"Library"; page:"library"; symbol:"library" }
            Nav { name:"Discover"; page:"discover"; symbol:"compass" }
            Nav { visible:!app.prefs.GroveHideCreate; name:"New instance"; page:"create"; symbol:"plus" }
            Nav { name:"Downloads"; page:"downloads"; symbol:"download"
                Rectangle { visible:app.pending>0; anchors.right:parent.right; anchors.rightMargin:app.smallRail?-5:4; y:app.smallRail?0:3; width:app.smallRail?16:21; height:width; radius:11; color:app.accent
                    Label { anchors.centerIn:parent; text:String(app.pending); font.pixelSize:11; font.bold:true; color:"#101115" }
                }
            }
        }
        Column {
            anchors.bottom: parent.bottom; anchors.bottomMargin: 14; spacing: 6
            Nav { visible:!app.prefs.GroveHideTools; name:"Tools"; page:"tools"; symbol:"more" }
            Nav { name:"Settings"; page:"settings"; symbol:"sliders"
                Rectangle { visible:app.updateReady; anchors.right:parent.right; y:8; width:7; height:7; radius:4; color:app.accent }
            }
            Rectangle { x: 16; width: rail.width-32; height: 1; color: "#31323a" }
            Hit {
                x: 12; width: rail.width-24; height: 55; caption: app.accountName||"Sign in"
                onClicked: app.go("accounts")
                Rectangle { anchors.fill: parent; color: parent.containsMouse?"#24262c":"transparent"; radius: 10 }
                Rectangle {
                    x: 9; y: 11; width: 34; height: 34; radius: 17; color: "#34363e"
                    Glyph { anchors.centerIn: parent; glyph:"user"; visible: !app.accountName }
                    Label { anchors.centerIn: parent; text: app.accountName.slice(0,1).toUpperCase(); font.bold: true }
                }
                Column {
                    visible: !app.smallRail; x: 54; y: 8
                    Label { width: 110; text: app.accountName||"Sign in"; font.weight: Font.DemiBold }
                    Label { text: "Minecraft account"; font.pixelSize: 12; color: app.muted }
                }
            }
        }
    }
    Item {
        id: main; y:app.topInset
        x: rail.width+app.gap; width: app.width-x-app.gap; height: parent.height-y
        Label {
            id:heading; y: 20; height: 43; font.pixelSize: 27; font.bold: true; font.letterSpacing: -0.6
            text: ({home:"Home",library:"Library",discover:"Discover",downloads:"Downloads",instance:"Instance",settings:"Settings",create:"New instance",tools:"Tools",accounts:"Profile",options:"Instance actions",sources:"Pack sources",importer:"Import"})[app.route]||""
        }
        Button {
            y: 23; anchors.right: parent.right
            symbol: ["instance","sources","tools","accounts","options","importer"].includes(app.route)?"back":app.route==="create"?"layers":app.route==="settings"?"sliders":app.route==="discover"?"compass":"plus"
            label: ({instance:"Library",create:"Pack sources",tools:"Home",accounts:"Home",options:"Instance",sources:"Back",importer:"New instance",settings:"Advanced",discover:"Other sources"})[app.route]||"New instance"
            onClicked: {
                if (app.route==="instance") app.go("library")
                else if (app.route==="settings") app.command("settings","")
                else if (app.route==="create"||app.route==="discover") app.openSources()
                else if (app.route==="sources") app.go(app.sourceOrigin)
                else if (app.route==="options") app.go("instance")
                else if (["accounts","tools"].includes(app.route)) app.go("home")
                else app.go("create")
            }
        }
        Loader {
            id: body
            onLoaded: reveal.restart()
            NumberAnimation { id:reveal; target:body; property:"opacity"; from:0.4; to:1; duration:app.reduced?0:160; easing.type:Easing.OutQuad }
            y: 82; height: parent.height-y-16; width: parent.width
            sourceComponent: ({home:homePage,library:libraryPage,create:createPage,tools:toolsPage,options:toolsPage,accounts:accountsPage,sources:sourcesPage,importer:importPage,discover:discoverPage,downloads:downloadsPage,instance:instancePage,settings:settingsPage})[app.route] || homePage
        }
    }
    component Banner: Rectangle {
        id: banner
        property var card
        color: "#1a2026"
        radius: 16
        Image {
            id: scene
            objectName: "instanceScene"
            readonly property bool logo: !!banner.card && implicitWidth>0 && implicitWidth<implicitHeight*1.3
            anchors.right: parent.right; anchors.verticalCenter:parent.verticalCenter
            width:logo?parent.width*0.38:parent.width; height:logo?parent.height*0.76:parent.height
            source: banner.card?(banner.card.cover||""):(app.items.length?"":"valley.jpg")
            asynchronous:true
            opacity:status===Image.Ready?1:0
            Behavior on opacity { NumberAnimation { duration:app.reduced?0:200 } }
            fillMode: logo?Image.PreserveAspectFit:Image.PreserveAspectCrop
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
        Button {
            anchors.right:parent.right; anchors.rightMargin:24; anchors.verticalCenter:parent.verticalCenter
            visible:!!banner.card && !banner.card.cover
            symbol:"picture"; label:"Add artwork"; onClicked:app.command("art",banner.card.key)
        }
        // Mask only the four outside corners without a shader dependency.
        Rectangle { anchors.fill: parent; anchors.margins: -8; radius: 24; color: "transparent"; border.width: 8; border.color: app.color }
        Column {
            x: 30; width: parent.width*0.64; anchors.verticalCenter: parent.verticalCenter; spacing: 6
            Label { text: banner.card?(banner.card.running?"IN GAME":app.route==="instance"?"INSTANCE OVERVIEW":banner.card.last?"CONTINUE PLAYING":"READY TO PLAY"):"JAVA EDITION"; color: app.accent; font.pixelSize: 11; font.bold:true; font.letterSpacing: 2 }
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
        property bool detailed: false
        clip: true; boundsBehavior: Flickable.StopAtBounds
        cellWidth: width/(tiles?Math.max(2,Math.floor(width/212)):1)
        readonly property bool gallery:tiles && app.shown.some(x=>!!x.cover)
        cellHeight: gallery?200:tiles?145:app.dense?68:84
        delegate: Item {
            id: game
            required property var modelData
            width: games.cellWidth; height: games.cellHeight
            Tile {
                width: parent.width-(games.tiles?10:0); stacked: games.tiles
                title: game.modelData.name
                cover:game.modelData.cover||""
                detailed:games.detailed
                gameTile:true; gallery:games.gallery
                sub: [game.modelData.running?"Running":"",game.modelData.version,game.modelData.group,game.modelData.date,games.detailed?game.modelData.played:""].filter(Boolean).join("  ·  ")
                symbol: "box"; art: game.modelData.icon
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: mouse=>{
                    if (mouse && mouse.button===Qt.RightButton) context.show(game.modelData,mapToItem(app,mouse.x,mouse.y))
                    else app.manage(game.modelData)
                }
            }
            Row {
                x: parent.width-width-(games.tiles?20:9); y: games.tiles?14:app.dense?11:19; spacing: 5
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
            Button { anchors.right:parent.right; y:headline.y-5; label:"Import from Prism"; symbol:"folder"; flat:true; visible:!home.latest; onClicked:app.command("migrate","") }
            Button { anchors.right: parent.right; y: headline.y-5; label:"View library"; symbol:"library"; flat:true; visible: !!home.latest; onClicked:app.go("library") }
            Games { y: headline.y+41; width: parent.width; height: parent.height-y; model: app.recent; visible: !!home.latest }
            Row {
                y: headline.y+40; width: parent.width; spacing: 12; visible: !home.latest
                Tile { width: (parent.width-24)/3; stacked:true; title:"Modpacks"; sub:"Browse Modrinth"; symbol:"compass"; tint:"#8dbdff"; onClicked: app.go("discover") }
                Tile { width: (parent.width-24)/3; stacked:true; title:"Mod loaders"; sub:"Fabric, Forge and more"; symbol:"layers"; tint:"#ffb783"; onClicked: app.createWithLoader() }
                Tile { width: (parent.width-24)/3; stacked:true; title:"Import"; sub:"From a file or URL"; symbol:"download"; onClicked: app.go("importer") }
            }
            Tile {
                visible: !home.latest && y+height<=parent.height
                y: headline.y+190; width: parent.width; symbol: app.accountName?"folder":"user"; tint:"#bbc5d9"
                title: app.accountName?"Open instances folder":"Connect your Minecraft account"
                sub: app.accountName?"View local files":"Sign in with Microsoft to play"
                onClicked: app.accountName?app.command("folderRoot",""):app.go("accounts")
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
                Button { label:["Grid","List","Details"][app.layoutMode]; caption:"Switch layout"; onClicked:app.layoutMode=(app.layoutMode+1)%3 }
                Button { symbol:"refresh"; caption:"Refresh"; onClicked:app.command("refresh","") }
            }
            Games { y:110; height:parent.height-y; width:parent.width; model:app.shown; tiles:app.layoutMode===0; detailed:app.layoutMode===2 }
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
            property string category: "Releases"
            property bool extras: false
            readonly property var matches: app.versions.filter(x=>
                (category==="Releases"?x.kind==="release":category==="Snapshots"?x.kind==="snapshot":!["release","snapshot"].includes(x.kind)) &&
                x.name.toLowerCase().includes(filter.value.toLowerCase().trim()))
            Field { width:parent.width; symbol:"box"; hint:"Name your instance (optional)"; value:app.customName; onValueChanged:app.customName=value }
            Item {
                id: choices
                y:58; width: parent.width; height: parent.height-y-62
                visible:!wizard.extras
                Item {
                    width:Math.floor(parent.width*0.49); height:parent.height
                    Label { text:"Minecraft version"; font.pixelSize:16; font.bold:true }
                    Row {
                        y:30; spacing:4
                        Repeater {
                            model:["Releases","Snapshots","Older"]
                            Button {
                                required property string modelData
                                flat:true; height:34; width:(choices.width*0.49-10)/3
                                label:modelData; selected:wizard.category===label
                                onClicked:{
                                    wizard.category=label
                                    filter.value=""
                                    if(wizard.matches.length) app.chosen=wizard.matches[0].name
                                }
                            }
                        }
                    }
                    Field { id:filter; y:73; width:parent.width; height:36; hint:"Filter versions" }
                    ListView {
                        id: versionRows; y:117; height:parent.height-y; width:parent.width; clip:true
                        model:wizard.matches
                        delegate: Button {
                            required property var modelData
                            width:versionRows.width-3; height:38; label:modelData.name; symbol:"box"; flat:true; alignStart:true
                            selected:app.chosen===label
                            onClicked:app.chosen=label
                        }
                        Button {
                            visible: !versionRows.count; anchors.centerIn:parent
                            label:app.loadingVersions?"Loading versions…":app.versions.length?"No matches · Clear":"Reload versions"
                            enabled:!app.loadingVersions
                            onClicked:{ if(app.versions.length)filter.value="";else app.go("create") }
                        }
                    }
                }
                Rectangle { x:parent.width/2; width:1; height:parent.height; color:"#2b2e36" }
                Item {
                    anchors.right:parent.right; width:parent.width*0.48; height:parent.height
                    Label { text:"Mod loader"; font.pixelSize:16; font.bold:true }
                    Grid {
                        id: loaderGrid; y:30; width:parent.width; columns:3; spacing:5
                        Repeater {
                            model:["Vanilla","Fabric","Forge","NeoForge","Quilt","LiteLoader"]
                            Button {
                                required property string modelData
                                width:(loaderGrid.width-10)/3; height:36; label:modelData
                                selected:app.loaderName===label; onClicked:app.loaderName=label
                            }
                        }
                    }
                    Label { y:121; width:parent.width; color:app.muted; text:app.loaderName==="Vanilla"?"No mods or loader":app.loaderName+"  /  "+app.chosen }
                    ListView {
                        id: buildRows; y:150; width:parent.width; height:parent.height-y; clip:true
                        visible:app.loaderName!=="Vanilla"; model:app.builds
                        delegate: Button {
                            required property string modelData
                            width:buildRows.width-3; height:38; flat:true; alignStart:true; label:modelData
                            selected:app.buildName===label; onClicked:app.buildName=label
                        }
                        Button {
                            visible:!buildRows.count; enabled:!app.loadingBuilds; anchors.centerIn:parent
                            label:app.loadingBuilds?"Finding builds…":"No builds available · Retry"
                            onClicked:app.loadBuilds(true)
                        }
                    }
                }
            }
            Column {
                y:60; width:parent.width; spacing:12; visible:wizard.extras
                Field { width:parent.width; hint:"Instance group (optional)"; symbol:"folder"; value:app.groupName; onValueChanged:app.groupName=value }
                Button { label:"Use instance template"; symbol:"layers"; selected:app.useTemplate; onClicked:app.useTemplate=!app.useTemplate }
                Label { text:"Install location"; color:app.muted }
                ListView {
                    id: locations; width:parent.width; height:Math.max(64,choices.height-148); clip:true; model:app.directories
                    delegate: Hit {
                        required property string modelData
                        required property int index
                        width:locations.width; height:40; caption:modelData
                        Rectangle { anchors.fill:parent; radius:8; color:parent.containsMouse?"#2a3033":"#1b1d22" }
                        Label { x:12; width:parent.width-24; height:parent.height; text:parent.modelData; elide:Text.ElideMiddle; color:parent.modelData===(app.destination||app.directories[0])?app.accent:"white" }
                        onClicked:{app.destination=modelData;app.creationError=""}
                    }
                }
            }
            Row {
                anchors.bottom:parent.bottom; spacing:6
                Button { label:wizard.extras?"Versions":"Options"; symbol:wizard.extras?"back":"sliders"; onClicked:wizard.extras=!wizard.extras }
                Button { label:"Import"; symbol:"download"; onClicked:app.go("importer") }
            }
            Label {
                x:245; anchors.bottom:parent.bottom; width:parent.width-x-132; height:40; font.pixelSize:13
                text:app.creationError||[app.chosen,app.loaderName,app.buildName].filter(Boolean).join("   /   ")
                color:app.creationError?"#ffa289":app.muted
            }
            Button {
                anchors.right:parent.right; anchors.bottom:parent.bottom; primary:true; symbol:"plus"; label:"Create"
                enabled:wizard.matches.some(x=>x.name===app.chosen) && (app.loaderName==="Vanilla"||!!app.buildName)
                onClicked:app.command("create",app.chosen)
            }
        }
    }
    Component {
        id: accountsPage
        Flickable {
            id: accounts
            property string removing: ""
            clip:true; contentHeight:accountColumn.height+10; boundsBehavior:Flickable.StopAtBounds
            Column {
                id:accountColumn; width:accounts.width; spacing:12
                Rectangle {
                    width:parent.width; height:116; color:"#1a1e24"; radius:14
                    Column {
                        x:20; y:15; spacing:5; width:parent.width-224
                        Label { text:app.accountName||"Minecraft"; font.pixelSize:21; font.bold:true; width:parent.width }
                        Label { text:"Library   /   "+app.items.length+" instances   ·   "+(app.items.reduce((n,x)=>n+(x.played?Number(x.seconds||0):0),0)/3600).toFixed(1)+" h tracked"; color:app.accent; width:parent.width }
                        Label { text:"Recent   /   "+app.recent.filter(x=>x.date).slice(0,3).map(x=>x.name).join("   ·   "); visible:app.recent.some(x=>!!x.date); width:parent.width; color:app.muted }
                    }
                    Button {
                        anchors.right:parent.right; anchors.rightMargin:15; anchors.verticalCenter:parent.verticalCenter
                        readonly property var player:app.profiles.find(x=>x.current&&x.online)
                        label:"3D skin & capes"; symbol:"user"; primary:true; enabled:!!player&&!player.busy
                        onClicked:app.command("account.skins",player.key)
                    }
                }
                Row {
                    spacing:8
                    Button { label:"Add Microsoft"; symbol:"plus"; primary:true; enabled:app.supportsMS; onClicked:app.command("signIn","") }
                    Button { label:"Add offline"; symbol:"user"; onClicked:app.command("offline","") }
                    Button { label:"No default"; selected:!app.accountName; onClicked:app.command("noDefault","") }
                }
                Label { text:app.profiles.length?"Choose a profile for your next launch.":"Sign in to add your first Minecraft account."; color:app.muted }
                Repeater {
                    model:app.profiles
                    Rectangle {
                        id: profile
                        required property var modelData
                        required property int index
                        width:accounts.width; height:135; color:"#1a1c22"; radius:14
                        border.color:modelData.current?"#65884c":"#30323b"
                        Rectangle {
                            x:17; y:16; width:44; height:44; radius:13; color:profile.modelData.current?"#30432b":"#30323b"
                            Label { anchors.centerIn:parent; font.bold:true; font.pixelSize:19; color:app.accent; text:profile.modelData.name.slice(0,1).toUpperCase() }
                        }
                        Label { x:76; y:14; text:profile.modelData.name; font.pixelSize:17; font.bold:true; width:parent.width-235 }
                        Label { x:76; y:40; text:(profile.modelData.online?"Microsoft":"Offline")+(profile.modelData.inUse?"   /   In use":profile.modelData.busy?"   /   Updating":""); color:app.muted }
                        Button {
                            anchors.right:parent.right; anchors.rightMargin:16; y:19
                            label:profile.modelData.current?"Default profile":"Set default"
                            selected:profile.modelData.current; enabled:!profile.modelData.busy
                            onClicked:app.command("account.use",profile.modelData.key)
                        }
                        Row {
                            x:16; y:80; spacing:6; visible:accounts.removing!==profile.modelData.key
                            Button { label:"Skins"; symbol:"picture"; enabled:profile.modelData.online&&!profile.modelData.busy; onClicked:app.command("account.skins",profile.modelData.key) }
                            Button { label:"Refresh"; symbol:"refresh"; enabled:profile.modelData.online&&!profile.modelData.busy; onClicked:app.command("account.refresh",profile.modelData.key) }
                            Button { label:"Up"; enabled:profile.index>0; onClicked:app.command("account.up",profile.modelData.key) }
                            Button { label:"Down"; enabled:profile.index+1<app.profiles.length; onClicked:app.command("account.down",profile.modelData.key) }
                            Button { label:"Remove"; flat:true; enabled:!profile.modelData.inUse&&!profile.modelData.busy; onClicked:accounts.removing=profile.modelData.key }
                        }
                        Row {
                            x:16; y:80; spacing:10; visible:accounts.removing===profile.modelData.key
                            Label { height:38; text:"Remove this account from Grove?"; color:"#ffb3a4" }
                            Button { label:"Cancel"; onClicked:accounts.removing="" }
                            Button { label:"Remove"; onClicked:{app.command("account.remove",profile.modelData.key);accounts.removing=""} }
                        }
                    }
                }
            }
        }
    }
    Component {
        id: toolsPage
        Item {
            id: tools
            readonly property bool instanceMode: app.route==="options"
            readonly property var entries: instanceMode?app.optionList:app.toolsList
            property string section: "All"
            Field { id:searchTool; width:parent.width; hint:"Search actions and folders" }
            Flickable {
                y:55; height:42; width:parent.width; contentWidth:toolTabs.width; clip:true
                Row {
                id:toolTabs; spacing:4
                Repeater {
                    model:["All"].concat(tools.entries.map(x=>x.section).filter((s,i,a)=>a.indexOf(s)===i))
                    Button { required property string modelData; label:modelData; selected:tools.section===label; flat:true; onClicked:tools.section=label }
                }
            }
            }
            ListView {
                id:actionList; width:parent.width; y:105; height:parent.height-y; clip:true; spacing:5
                model:tools.entries.filter(x=>(tools.section==="All"||x.section===tools.section) && (x.title+" "+x.section).toLowerCase().includes(searchTool.value.toLowerCase()))
                delegate: Hit {
                    id:actionRow
                    required property var modelData
                    width:actionList.width; height:53; caption:modelData.title; enabled:modelData.available; opacity:enabled?1:0.42
                    Rectangle { anchors.fill:parent; radius:10; color:actionRow.containsMouse?"#292d34":"#1b1d23"; border.color:actionRow.activeFocus?app.accent:"transparent" }
                    Glyph { x:16; y:17; glyph:actionRow.modelData.section==="Folders"?"folder":actionRow.modelData.checked?"star":"right"; ink:app.accent }
                    Label { x:49; height:parent.height; width:parent.width-250; text:actionRow.modelData.title; font.weight:Font.DemiBold }
                    Label { anchors.right:parent.right; anchors.rightMargin:18; height:parent.height; text:[actionRow.modelData.section,actionRow.modelData.shortcut].filter(Boolean).join("    /    "); color:app.muted; font.pixelSize:12 }
                    onClicked:{
                        app.command(tools.instanceMode?"option":"tool",String(modelData.index))
                        if (tools.instanceMode) app.route="instance"
                    }
                }
                Label { anchors.centerIn:parent; visible:!actionList.count; text:"No matching actions"; color:app.muted }
            }
        }
    }
    Component {
        id: sourcesPage
        Flickable {
            id:sources; clip:true; contentHeight:catalog.height; boundsBehavior:Flickable.StopAtBounds
            Grid {
                id:catalog; width:sources.width; columns:2; spacing:10
                Repeater {
                    model:[["Minecraft","Versions and mod loaders","box","create"],["Import","File or URL","download","importer"],["Modrinth","Browse modpacks","compass","discover"],["CurseForge","Browse modpacks","layers","flame"],["ATLauncher","Browse packs","box","atl"],["Technic","Browse packs","layers","technic"],["FTB","Browse packs","box","ftb"],["FTB Legacy","Older packs","folder","legacy_ftb"],["FTB App","Import installed packs","download","import_ftb"]].filter(x=>x[3]!=="flame"||app.supportsCF)
                    Tile {
                        required property var modelData
                        width:(catalog.width-10)/2; title:modelData[0]; sub:modelData[1]; symbol:modelData[2]
                        onClicked: ["create","importer","discover"].includes(modelData[3])?app.go(modelData[3]):app.command("source",modelData[3])
                    }
                }
            }
        }
    }
    Component {
        id: importPage
        Column {
            spacing:14
            Tile { title:"Choose a modpack"; sub:"ZIP or MRPACK archive"; symbol:"folder"; width:parent.width; onClicked:app.command("browse","") }
            Field {
                id:pathField; maxChars:4096; width:parent.width; hint:"File path or download URL"; symbol:"download"
                value:app.importPath
                onValueChanged:{app.importPath=value;app.importError=""}
                Connections { target:app; function onImportPathChanged(){ if(pathField.value!==app.importPath) pathField.value=app.importPath } }
            }
            Field { width:parent.width; hint:"Instance name (optional)"; symbol:"box"; value:app.importName; onValueChanged:app.importName=value }
            Label { text:app.importError; color:"#ffa28a"; width:parent.width; visible:!!text }
            Button { primary:true; label:"Import instance"; enabled:!!app.importPath.trim(); onClicked:app.command("import",app.importPath) }
        }
    }
    Component {
        id: discoverPage
        Item {
            id:catalog
            property var project:null
            property int slide:0
            readonly property var current:app.items.find(x=>x.key===app.target)||null
            function focusSearch(){ project=null; term.focusInput() }
            function refresh(){ targets.visible=false; project=null; app.searchPacks(term.value) }
            Row {
                id:types; spacing:4
                Repeater {
                    model:[["Modpacks","modpack"],["Mods","mod"],["Shaders","shader"],["Resource packs","resourcepack"]]
                    Button {
                        required property var modelData
                        label:modelData[0]; flat:true; selected:app.category===modelData[1]
                        onClicked:{ app.category=modelData[1]; if(!app.target&&app.active) app.target=app.active.key; catalog.refresh() }
                    }
                }
            }
            Button {
                anchors.right:parent.right; label:app.curse?"CurseForge":"Modrinth"; symbol:"down"
                onClicked:if(app.supportsCF){app.curse=!app.curse;catalog.refresh()}else app.notice="CurseForge needs an API key in Advanced settings."
            }
            Field { id:term; y:50; width:parent.width-102; hint:"Search "+(app.curse?"CurseForge":"Modrinth"); value:app.catalogTerm; onAccepted:catalog.refresh() }
            Button { y:50; anchors.right:parent.right; height:43; width:92; label:"Search"; primary:true; onClicked:catalog.refresh() }
            Rectangle {
                id:destinationBar; y:103; width:parent.width; height:44; radius:10; color:"#1b1e24"; visible:app.category!=="modpack"
                Label { x:14; width:parent.width-166; height:44; text:catalog.current?"For   "+catalog.current.name+"   /   "+catalog.current.version:"Select an instance to check compatibility" }
                Button { anchors.right:parent.right; anchors.rightMargin:4; y:3; label:app.items.length?"Change instance":"Create instance"; onClicked:if(app.items.length) targets.visible=!targets.visible; else app.go("create") }
            }
            Rectangle {
                id:targets; visible:false; z:5; y:149; width:parent.width; height:Math.min(205,parent.height-y,targetList.contentHeight+12)
                color:"#23262e"; border.color:"#3a3d45"; radius:12
                ListView {
                    id:targetList; anchors.fill:parent; anchors.margins:6; clip:true; model:app.items
                    delegate:Button {
                        required property var modelData
                        label:modelData.name.slice(0,42)+"   ·   "+modelData.version; flat:true; alignStart:true; width:targetList.width
                        onClicked:{app.target=modelData.key;targets.visible=false;catalog.refresh()}
                    }
                }
            }
            Item {
                id:shelf; y:destinationBar.visible?159:108; width:parent.width; height:parent.height-y
                Label { visible:!results.count && !catalog.project; anchors.centerIn:parent; color:app.muted; text:app.searching?"Searching…":app.searchError?"Provider unavailable. Try again or switch providers.":"No matching projects" }
                Rectangle {
                    visible:app.searching; width:parent.width; height:3; radius:2; color:"#2d3337"
                    Rectangle { width:app.prefs.GroveMotionOff?parent.width:parent.width*0.28; height:3; radius:2; color:app.accent
                        NumberAnimation on x { running:app.searching&&!app.prefs.GroveMotionOff; from:0; to:shelf.width*0.72; duration:950; loops:Animation.Infinite }
                    }
                }
                ListView {
                    id:results; anchors.fill:parent; spacing:8; clip:true; visible:!catalog.project
                    model:app.packs
                    delegate:Tile {
                        required property var modelData
                        title:modelData.title+(modelData.author?"   ·   "+modelData.author:""); sub:modelData.description||""; art:modelData.icon_url||""; symbol:"box"; width:results.width
                        onClicked:{catalog.slide=0; catalog.project=modelData}
                    }
                }
                Flickable {
                    id:projectDetails; visible:!!catalog.project; anchors.fill:parent; clip:true; contentHeight:projectInfo.height+12
                    readonly property var dataRow:catalog.project||({})
                    readonly property var shots:dataRow.shots||[]
                    Column {
                        id:projectInfo; width:projectDetails.width; spacing:12
                        Row {
                            width:parent.width
                            Button { id:backToResults; symbol:"back"; label:"Results"; flat:true; onClicked:catalog.project=null }
                            Item { width:parent.width-installBtn.width-backToResults.width; height:1 }
                            Button { id:installBtn; label:app.category==="modpack"?"Create instance":"Install"; primary:true; symbol:"download"; enabled:app.category==="modpack"||!!catalog.current; onClicked:app.command("install",projectDetails.dataRow.project_id) }
                        }
                        Label { text:projectDetails.dataRow.title||""; width:parent.width; font.pixelSize:24; font.bold:true }
                        Label { text:[projectDetails.dataRow.author,projectDetails.dataRow.count?projectDetails.dataRow.count+" downloads":""].filter(Boolean).join("   /   "); width:parent.width; color:app.accent }
                        Label { text:projectDetails.dataRow.description||""; width:parent.width; wrapMode:Text.Wrap; elide:Text.ElideNone }
                        Image { visible:projectDetails.shots.length>0; source:projectDetails.shots[catalog.slide]||""; width:parent.width; height:230; fillMode:Image.PreserveAspectFit; asynchronous:true; sourceSize.width:1280 }
                        Row {
                            visible:projectDetails.shots.length>1; spacing:6
                            Repeater { model:projectDetails.shots.length
                                Button { required property int index; label:String(index+1); selected:catalog.slide===index; onClicked:catalog.slide=index }
                            }
                        }
                    }
                }
            }
        }
    }
    Component {
        id:downloadsPage
        Item {
            Label { text:app.pending?app.pending+" in queue":"Install history"; color:app.muted; height:34 }
            Label { anchors.centerIn:parent; visible:!app.downloads.length; color:app.muted; text:"Mods, shaders and resource packs installed from Discover appear here." }
            ListView {
                id:transfers; y:46; height:parent.height-y; width:parent.width; clip:true; spacing:8; model:app.downloads
                delegate:Rectangle {
                    id:transfer; required property var modelData
                    width:transfers.width; height:86; radius:12; color:"#1b1d23"
                    property string phase:modelData.state
                    function control(action) { app.command("transfer",action+"/"+modelData.number) }
                    Column {
                        x:16; y:12; spacing:5; width:transfer.width-actions.width-44
                        Label { width:parent.width; text:transfer.modelData.name; font.weight:Font.DemiBold }
                        Label { width:parent.width; font.pixelSize:12; text:transfer.phase+"   "+transfer.modelData.detail; color:transfer.phase==="Failed"?"#ffad93":app.muted }
                    }
                    Rectangle { x:16; y:66; width:parent.width-32; height:4; radius:2; color:"#30343d"
                        Rectangle { width:parent.width*transfer.modelData.ratio; height:4; radius:2; color:app.accent; Behavior on width { NumberAnimation { duration:app.reduced?0:180 } } }
                    }
                    Row {
                        id:actions; anchors.right:parent.right; anchors.rightMargin:14; y:14; spacing:6
                        Button { visible:["Queued","Downloading","Paused"].includes(transfer.phase); label:transfer.phase==="Paused"?"Resume":"Pause"; onClicked:transfer.control(transfer.phase==="Paused"?"resume":"pause") }
                        Button { visible:!!transfer.modelData.number; label:["Failed","Cancelled"].includes(transfer.phase)?"Retry":"Cancel"; onClicked:transfer.control(label==="Retry"?"retry":"cancel") }
                    }
                }
            }
        }
    }
    Component {
        id: instancePage
        Item {
            id: detail
            readonly property var card:app.active||({})
            readonly property bool editable:!!card.editable && !card.running
            readonly property bool saves:app.editorTab==="worlds"
            readonly property bool consoleTab:app.editorTab==="console"
            readonly property bool overview:app.editorTab==="overview"
            readonly property bool memory:app.editorTab==="memory"
            function action(verb) { if(card.key) app.command(verb,card.key) }
            Row {
                width:parent.width; spacing:4
                Repeater {
                    model:[["Overview","overview"],["Mods","mods"],["Packs","resourcepacks"],["Shaders","shaderpacks"],["Worlds","worlds"],["Memory","memory"],["Console","console"]]
                    Button {
                        required property var modelData
                        label:modelData[0]; selected:app.editorTab===modelData[1]; flat:true
                        width:(detail.width-24)/7
                        onClicked:app.editorTab=modelData[1]
                    }
                }
            }
            Loader {
                id:sectionLoader; y:54; width:parent.width; height:parent.height-y
                sourceComponent:detail.overview?summaryPage:detail.memory?memoryPage:detail.consoleTab?logPage:filesPage
                onLoaded:fade.restart()
                NumberAnimation { id:fade; target:sectionLoader; property:"opacity"; from:0.5; to:1; duration:app.reduced?0:125 }
            }
            Component {
                id:summaryPage
                Flickable {
                    id:summary; clip:true; contentHeight:overviewContent.height+10; boundsBehavior:Flickable.StopAtBounds
                    Column {
                        id:overviewContent; width:summary.width; spacing:14
                        Banner { width:parent.width; height:212; card:app.active }
                        Flow {
                            width:parent.width; spacing:6
                            Button { symbol:"folder"; label:"Folder"; onClicked:detail.action("folder") }
                            Button { symbol:"star"; label:detail.card.pinned?"Unpin":"Pin"; onClicked:detail.action("pin") }
                            Button { label:"Update pack"; visible:!!detail.card.managed; enabled:detail.editable; onClicked:detail.action("managed") }
                            Button { label:"Rename"; enabled:detail.editable; onClicked:detail.action("rename") }
                            Button { label:"Change icon"; onClicked:detail.action("icon") }
                            Button { visible:!!detail.card.cover; label:"Change artwork"; symbol:"picture"; onClicked:detail.action("art") }
                            Button { visible:!!detail.card.customArt; label:"Remove custom artwork"; onClicked:detail.action("resetArt") }
                        }
                        Grid {
                            width:parent.width; columns:2; spacing:10
                            Repeater {
                                model:[["Versions",detail.card.version||"Minecraft and mod loaders","box","version"],["Java & launch","Advanced settings","sliders","settingsPage"],["Screenshots","Open gallery","picture","screenshots"],["Memory",(detail.card.memory||4096)+" MiB maximum","layers","memory"]]
                                Tile {
                                    required property var modelData
                                    width:(summary.width-10)/2; title:modelData[0]; sub:modelData[1]; symbol:modelData[2]
                                    enabled:detail.editable; opacity:enabled?1:0.5
                                    onClicked:if(modelData[3]==="memory") app.editorTab="memory"; else detail.action(modelData[3])
                                }
                            }
                        }
                    }
                }
            }
            Component {
                id:filesPage
                Item {
                    id:files
                    Connections { target:app; function onEditorTabChanged() { filterText.value="" } }
                    readonly property var filtered:Array.from(app.entries).filter(x=>(x.name+" "+x.info+" "+x.key).toLowerCase().includes(filterText.value.trim().toLowerCase()))
                    Label { width:parent.width-actions.width-12; height:38; text:(detail.card.name||"")+"   ·   "+files.filtered.length; font.pixelSize:18; font.bold:true }
                    Row {
                        id:actions; anchors.right:parent.right; spacing:6
                        Button { label:"Update all"; visible:!detail.saves; enabled:detail.editable; onClicked:detail.action("updates") }
                        Button { label:"Download"; primary:true; visible:!detail.saves; enabled:detail.editable; onClicked:{app.target=detail.card.key;app.category=app.editorTab==="mods"?"mod":app.editorTab==="shaderpacks"?"shader":"resourcepack";app.catalogTerm="";app.go("discover")} }
                        Button { label:"Advanced"; enabled:detail.editable; onClicked:detail.action(app.editorTab) }
                    }
                    Field { id:filterText; y:52; width:parent.width; hint:detail.saves?"Search worlds":"Search by name, version or filename" }
                    ListView {
                        id:fileList; y:110; width:parent.width; height:parent.height-y; clip:true; spacing:6
                        model:files.filtered; boundsBehavior:Flickable.StopAtBounds
                        delegate: Rectangle {
                            id:entry; required property var modelData
                            width:fileList.width; height:modelData.warning?87:65; color:"#1a1c22"; radius:10
                            Glyph { x:19; anchors.verticalCenter:parent.verticalCenter; glyph:detail.saves?"world":"layers"; visible:!entry.modelData.icon; ink:app.accent }
                            Image { x:12; y:15; width:35; height:35; source:entry.modelData.icon||""; fillMode:Image.PreserveAspectFit; cache:false }
                            Column {
                                x:60; width:parent.width-195; anchors.verticalCenter:parent.verticalCenter; spacing:3
                                Label { text:entry.modelData.name||entry.modelData.key; width:parent.width; font.weight:Font.DemiBold }
                                Label { text:entry.modelData.warning||""; visible:!!text; width:parent.width; color:"#ffbf89"; font.pixelSize:12 }
                                Label { text:entry.modelData.info.trim()||entry.modelData.key; width:parent.width; color:app.muted; font.pixelSize:12 }
                            }
                            Button {
                                anchors.right:parent.right; anchors.rightMargin:12; anchors.verticalCenter:parent.verticalCenter
                                enabled:detail.editable; selected:!detail.saves && !!entry.modelData.enabled
                                label:detail.saves?"Back up":selected?"Enabled":"Disabled"
                                onClicked:detail.action((detail.saves?"copy/":"toggle/"+app.editorTab+"/")+entry.modelData.key)
                            }
                        }
                        Label { anchors.centerIn:parent; visible:!fileList.count; color:app.muted; text:filterText.value?"No matches":detail.saves?"No worlds found":"No files found" }
                    }
                }
            }
            Component {
                id:memoryPage
                Rectangle {
                    id:ram; color:"#191b21"; radius:15
                    property int floorMiB:Math.max(512,Number(detail.card.minimum||512))
                    property int limit:Math.max(floorMiB,app.ramLimit)
                    property int value:Math.min(limit,Math.max(floorMiB,Number(detail.card.memory||4096)))
                    function adjust(n) { value=Math.max(floorMiB,Math.min(limit,n)) }
                    Column {
                        x:26; y:24; width:parent.width-52; spacing:18
                        Label { width:parent.width; text:(detail.card.name||"")+"   /   Maximum memory"; font.pixelSize:20; font.bold:true }
                        Label { text:ram.value+" MiB"; font.pixelSize:32; color:app.accent; font.bold:true }
                        Hit {
                            id:slider; width:parent.width; height:30; enabled:detail.editable
                            caption:"Maximum memory, "+ram.value+" MiB"; Accessible.role:Accessible.Slider
                            function move(px) { ram.adjust(Math.round((ram.floorMiB+(px-9)/(width-18)*(ram.limit-ram.floorMiB))/256)*256) }
                            onPressed:mouse=>move(mouse.x)
                            onPositionChanged:mouse=>{if(pressed) move(mouse.x)}
                            Keys.onLeftPressed:ram.adjust(ram.value-256)
                            Keys.onRightPressed:ram.adjust(ram.value+256)
                            Rectangle { y:12; height:6; radius:3; width:parent.width; color:"#363941" }
                            Rectangle { y:12; height:6; radius:3; width:knob.x+9; color:app.accent }
                            Rectangle { id:knob; x:(parent.width-18)*(ram.value-ram.floorMiB)/Math.max(1,ram.limit-ram.floorMiB); y:6; width:18; height:18; radius:9; color:slider.activeFocus?"white":app.accent }
                        }
                        Label { text:"Current limit   "+(detail.card.memory||4096)+" MiB   ·   "+(detail.card.overrideRam?"Instance override":"Global default"); color:app.muted }
                        Label { text:"Leave memory available for Windows and other apps."; color:ram.value>app.ramLimit*0.8?"#ffb783":app.muted }
                        Row {
                            spacing:8; enabled:detail.editable
                            Button { label:"Save limit"; primary:true; enabled:app.ramLimit>=ram.floorMiB; onClicked:detail.action("ram/"+ram.value) }
                            Button { label:"Use global default"; onClicked:{ram.value=Qt.binding(()=>Number(detail.card.memory||4096)); detail.action("defaultRam")} }
                        }
                    }
                }
            }
            Component {
                id:logPage
                Item {
                    Label { text:detail.card.name||""; width:parent.width-345; height:38; font.pixelSize:18; font.bold:true }
                    Row {
                        anchors.right:parent.right; spacing:8
                        Button { id:follow; label:"Follow"; selected:true; onClicked:{selected=!selected;if(selected) lines.positionViewAtEnd()} }
                        Button { label:"Analyze"; onClicked:detail.action("diagnose") }
                        Button { label:"Full console"; onClicked:detail.action("console") }
                    }
                    Label { id:hintLine; y:48; width:parent.width; wrapMode:Text.Wrap; elide:Text.ElideNone; color:"#ffbf89"; text:app.diagnosis }
                    ListView {
                        id:lines; y:hintLine.y+hintLine.height+10; width:parent.width; height:parent.height-y; clip:true; model:app.liveLog
                        onCountChanged:if(follow.selected) positionViewAtEnd()
                        delegate:Text {
                            required property string display
                            width:lines.width; text:display; textFormat:Text.PlainText; wrapMode:Text.WrapAnywhere
                            font.family:"Consolas"; font.pixelSize:13; color:"#ccd3dc"
                        }
                        Label { anchors.centerIn:parent; text:"Game output will appear here when you launch."; visible:!lines.count; color:app.muted }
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
                Tile { title:app.accountName||"Sign in"; sub:"Manage Minecraft accounts"; width:parent.width; symbol:"user"; onClicked:app.go("accounts") }
                Label { text:"Appearance"; font.pixelSize:18; font.bold:true }
                Row {
                    spacing:10
                    Repeater {
                        model:["#bbf57d","#82dbcb","#89beff","#ffba81","#ef9fb3","#c0b4ff","#e4ebef"]
                        Hit {
                            required property string modelData
                            width:40; height:40; caption:"Accent "+modelData; onClicked:app.command("accent",modelData)
                            Rectangle { anchors.fill:parent; radius:20; color:parent.modelData; border.width:app.accent.toString()===parent.modelData?3:0; border.color:"white" }
                        }
                    }
                }
                Flow {
                    width:parent.width; spacing:6
                    Button { symbol:"picture"; label:app.wallpaper?"Replace background":"Choose background"; onClicked:app.command("wall","") }
                    Button { label:"Clear"; visible:!!app.wallpaper; onClicked:app.command("clearWall","") }
                    Button { label:"Blur   "+(app.prefs.GroveBlur||0); onClicked:app.command("blur",String(({0:4,4:12,12:24,24:40,40:0})[app.prefs.GroveBlur]||0)) }
                    Button { label:"Darkness   "+(app.prefs.GroveDim||0)+"%"; onClicked:app.command("dim",String(((app.prefs.GroveDim||0)+15)%105)) }
                }
                Label { text:"Launcher"; font.pixelSize:18; font.bold:true }
                Row {
                    spacing:6
                    Button { label:"Import from Prism"; symbol:"folder"; onClicked:app.command("migrate","") }
                    Button { label:"View backups"; onClicked:app.command("backups","") }
                    Button { label:app.updateReady?"View update":"Check for updates"; onClicked:app.command(app.updateReady?"openBuild":"checkBuild","") }
                }
                Label { text:app.updateText; color:app.muted; visible:!!text; width:parent.width }
                Repeater {
                    model:[["GroveCompact","Compact spacing"],["GroveMotionOff","Reduce motion"],["GroveRail","Icons-only sidebar"],["GroveHideCreate","Hide New instance shortcut"],["GroveHideTools","Hide Tools shortcut"],["GroveAutoCheck","Check for Grove updates on startup"],["GroveBackups","Back up instances before Modrinth and CurseForge pack updates"],["LaunchMaximized","Start Minecraft maximized"],["ShowConsole","Open console on launch"],["ShowConsoleOnError","Show console on error"],["ShowGameTime","Display playtime"],["EditInstanceOnDoubleClick","Edit on double-click in Classic"]]
                    Hit {
                        id: setting
                        required property var modelData
                        readonly property bool checked:!!app.prefs[modelData[0]]
                        width:options.width; height:56; caption:modelData[1]; onClicked:app.command("pref",modelData[0])
                        Rectangle { anchors.fill:parent; radius:10; color:setting.containsMouse?"#262932":"#1a1c22"; border.color:setting.activeFocus?app.accent:"transparent" }
                        Label { x:18; height:parent.height; text:setting.modelData[1] }
                        Rectangle {
                            x:parent.width-64; y:16; width:44; height:24; radius:12; color:setting.checked?app.accent:"#42454f"
                            Rectangle { x:setting.checked?23:3; y:3; width:18; height:18; radius:9; color:setting.checked?"#172318":"#d8d9df"; Behavior on x { NumberAnimation { duration:app.reduced?0:120 } } }
                        }
                    }
                }
                Tile { width:parent.width; title:"Classic mode"; sub:"Return to Prism’s full interface    ·    Ctrl+Shift+L"; symbol:"library"; onClicked:app.command("classic","") }
                Label { text:"Grove    /    Unofficial fork of Prism Launcher 12.0.0"; font.pixelSize:12; color:app.muted }
            }
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    width: 1440
    height: 820
    minimumWidth: 1050
    minimumHeight: 700
    visible: true
    title: "Cats M.S · 3.0"
    color: bg

    property var themePalettes: ({
        "Cats Velvet": {
            bg: "#0e1015", card: "#161a22", cardAlt: "#11151d", border: "#293142",
            text: "#f5f7fb", muted: "#929bad", accent: "#f6c453", secondary: "#d78acb", selected: "#292519", accentText: "#17140c"
        },
        "Midnight": {
            bg: "#0b111b", card: "#121d2d", cardAlt: "#0e1724", border: "#24364f",
            text: "#eef5ff", muted: "#93a9c4", accent: "#66c2ff", secondary: "#82e0d3", selected: "#172d42", accentText: "#081521"
        },
        "Graphite": {
            bg: "#111315", card: "#1c2024", cardAlt: "#171a1e", border: "#343b42",
            text: "#f0f1f2", muted: "#9ba2a8", accent: "#d5a86c", secondary: "#8fb2d8", selected: "#30271d", accentText: "#19130b"
        }
    })
    property var currentThemeColors: themePalettes[appSettings.theme] || themePalettes["Cats Velvet"]
    property color bg: currentThemeColors.bg
    property real panelAlpha: appSettings.panelOpacity
    property color card: Qt.rgba(currentThemeColors.card.r, currentThemeColors.card.g, currentThemeColors.card.b, panelAlpha)
    property color cardAlt: Qt.rgba(currentThemeColors.cardAlt.r, currentThemeColors.cardAlt.g, currentThemeColors.cardAlt.b, Math.min(1.0, panelAlpha + 0.035))
    property color border: Qt.rgba(currentThemeColors.border.r, currentThemeColors.border.g, currentThemeColors.border.b, Math.min(1.0, panelAlpha + 0.10))
    property color textMain: currentThemeColors.text
    property color muted: currentThemeColors.muted
    property color accent: appSettings.customAccentColor !== "" ? appSettings.customAccentColor : currentThemeColors.accent
    property color secondaryAccent: appSettings.customSecondaryColor !== "" ? appSettings.customSecondaryColor : currentThemeColors.secondary
    property color selection: appSettings.customAccentColor !== ""
                              ? Qt.rgba(accent.r * 0.20 + secondaryAccent.r * 0.035,
                                        accent.g * 0.20 + secondaryAccent.g * 0.035,
                                        accent.b * 0.20 + secondaryAccent.b * 0.035, 1.0)
                              : currentThemeColors.selected
    property color accentText: appSettings.customAccentColor !== ""
                               ? (accent.r * 0.299 + accent.g * 0.587 + accent.b * 0.114 > 0.56 ? "#17140c" : "#f5f7fb")
                               : currentThemeColors.accentText
    property bool miniMode: false
    property real normalWidth: 1440
    property real normalHeight: 820
    property int selectedTrack: tracksView.currentIndex

    property var currentPlaylistTracks: playlists.revision >= 0 ? playlists.currentTracks() : []

    component CircularCover: Item {
        id: circularCover
        property url source: ""
        property real cornerRadius: -1
        property color ringColor: "transparent"
        property real ringWidth: 0

        Rectangle {
            anchors.fill: parent
            radius: circularCover.cornerRadius >= 0 ? circularCover.cornerRadius : width / 2
            color: window.cardAlt
            border.color: window.border
            border.width: 0.7
            visible: circularCoverSource.status !== Image.Ready
        }

        Text {
            anchors.centerIn: parent
            text: "♫"
            color: window.accent
            font.pixelSize: Math.max(16, Math.min(circularCover.width, circularCover.height) * 0.48)
            font.bold: true
            visible: circularCoverSource.status !== Image.Ready
        }

        Image {
            id: circularCoverSource
            anchors.fill: parent
            source: circularCover.source
            sourceSize.width: Math.max(96, Math.min(512, circularCover.width * 2))
            sourceSize.height: Math.max(96, Math.min(512, circularCover.height * 2))
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            mipmap: false
            visible: false
        }

        Item {
            id: circularCoverMask
            anchors.fill: parent
            visible: false
            layer.enabled: true
            Rectangle {
                anchors.fill: parent
                radius: circularCover.cornerRadius >= 0 ? circularCover.cornerRadius : width / 2
                color: "white"
            }
        }

        MultiEffect {
            anchors.fill: parent
            source: circularCoverSource
            maskEnabled: true
            maskSource: circularCoverMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 0.18
        }

        Rectangle {
            anchors.fill: parent
            radius: circularCover.cornerRadius >= 0 ? circularCover.cornerRadius : width / 2
            color: "transparent"
            border.color: circularCover.ringColor
            border.width: circularCover.ringWidth
        }
    }

    component CatsTabButton: TabButton {
        property color activeFill: "#f6c453"
        property color inactiveFill: "#292519"
        property color activeInk: "#17140c"
        property color inactiveInk: "#929bad"
        property color outline: "#4a4128"

        implicitWidth: 112
        implicitHeight: 38
        contentItem: Text {
            text: parent.text
            color: parent.checked ? parent.activeInk : parent.inactiveInk
            font.pixelSize: 12
            font.bold: parent.checked
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: height / 2
            color: parent.checked ? parent.activeFill : parent.inactiveFill
            border.width: 1
            border.color: parent.checked ? parent.activeFill : parent.outline
        }
    }

    function timeText(ms) {
        const seconds = Math.floor(Math.max(0, ms) / 1000)
        const minutes = Math.floor(seconds / 60)
        return minutes + ":" + String(seconds % 60).padStart(2, "0")
    }

    function addSelectedToQueue(next) {
        if (tracksView.currentIndex < 0) return
        if (next) player.enqueueNext(tracksView.currentIndex)
        else player.enqueue(tracksView.currentIndex)
    }

    FileDialog {
        id: fileDialog
        title: "Añadir canciones a Cats M.S"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Audio (*.mp3 *.flac *.ogg *.opus *.m4a *.wav *.aac *.oga *.aiff *.wma)", "Todos los archivos (*)"]
        onAccepted: trackLibrary.addFiles(selectedFiles)
    }

    FolderDialog {
        id: folderDialog
        title: "Añadir carpeta de música"
        onAccepted: trackLibrary.addFolder(selectedFolder)
    }

    Item {
        anchors.fill: parent
        Rectangle { anchors.fill: parent; color: window.bg }
        Image {
            anchors.fill: parent
            source: appSettings.backgroundImage.toString()
            visible: source !== ""
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
        }
        Rectangle {
            anchors.fill: parent
            color: window.bg
            opacity: appSettings.backgroundImage.toString() !== "" ? 0.58 : 1.0
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        Rectangle {
            id: header
            Layout.fillWidth: true
            Layout.preferredHeight: 50
            radius: 16
            color: window.card
            border.color: window.border

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 9

                Image {
                    source: "qrc:/cats/resources/logo.png"
                    sourceSize.width: 36
                    sourceSize.height: 36
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36
                    fillMode: Image.PreserveAspectFit
                    mipmap: true
                }

                ColumnLayout {
                    spacing: 1
                    Text { text: "Cats M.S"; color: window.textMain; font.pixelSize: 18; font.bold: true }
                    Text { text: "LOCAL MUSIC & QUEUE STUDIO"; color: window.accent; font.pixelSize: 9; font.bold: true; font.letterSpacing: 1.0 }
                }

                Item { Layout.fillWidth: true }

                Rectangle {
                    Layout.preferredWidth: 132
                    Layout.preferredHeight: 32
                    radius: 10
                    color: window.cardAlt
                    border.color: window.border
                    Row {
                        anchors.centerIn: parent
                        spacing: 8
                        Rectangle { width: 7; height: 7; radius: 4; color: player.audioEngineReady ? "#58c994" : "#e06c75"; anchors.verticalCenter: parent.verticalCenter }
                        Text { text: player.audioEngineReady ? "Motor de audio" : "Audio no disponible"; color: window.muted; font.pixelSize: 11 }
                    }
                }

                Button {
                    text: "⚙ Configuración"
                    onClicked: settingsDialog.open()
                    contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 10; color: window.cardAlt; border.color: window.border }
                    Layout.preferredHeight: 32
                }

                Button {
                    text: window.miniMode ? "▣ Normal" : "▣ Modo mini"
                    onClicked: {
                        if (!window.miniMode) {
                            window.normalWidth = window.width
                            window.normalHeight = window.height
                            window.minimumWidth = 600
                            window.minimumHeight = 240
                            window.miniMode = true
                            window.width = 760
                            window.height = 260
                        } else {
                            window.miniMode = false
                            window.minimumWidth = 1050
                            window.minimumHeight = 700
                            window.width = window.normalWidth
                            window.height = window.normalHeight
                        }
                    }
                    contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 10; color: window.cardAlt; border.color: window.border }
                    Layout.preferredHeight: 32
                }
            }
        }

        RowLayout {
            id: mainContent
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16
            visible: !window.miniMode

            Rectangle {
                id: leftPanel
                Layout.preferredWidth: Math.min(700, Math.max(390, window.width * 0.39))
                Layout.fillHeight: true
                radius: 18
                color: window.card
                border.color: window.border

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 22
                    spacing: 11

                    Text {
                        text: "REPRODUCIENDO AHORA"
                        color: window.accent
                        font.pixelSize: 11
                        font.bold: true
                        font.letterSpacing: 1.15
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Item { Layout.fillHeight: true }

                    Rectangle {
                        id: heroCover
                        Layout.preferredWidth: Math.min(300, leftPanel.width - 70)
                        Layout.preferredHeight: Math.min(300, leftPanel.width - 70)
                        Layout.alignment: Qt.AlignHCenter
                        radius: 28
                        color: window.cardAlt
                        border.color: window.accent
                        border.width: 2
                        clip: true
                        SequentialAnimation on scale {
                            running: player.playing
                            loops: Animation.Infinite
                            NumberAnimation { from: 1.0; to: 1.035; duration: 520; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 1.035; to: 1.0; duration: 520; easing.type: Easing.InOutSine }
                        }

                        CircularCover {
                            anchors.fill: parent
                            anchors.margins: 5
                            source: player.currentCoverUrl
                            cornerRadius: 24
                        }
                    }

                    Text {
                        text: player.currentTitle
                        color: window.textMain
                        font.pixelSize: 23
                        font.bold: true
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: player.currentArtist
                        color: window.accent
                        font.pixelSize: 15
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: player.currentAlbum
                        color: window.muted
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: player.currentLyricLine
                        color: window.textMain
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        maximumLineCount: 2
                        Layout.fillWidth: true
                        visible: text.length > 0
                    }

                    Item { Layout.fillHeight: true }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 18
                color: window.card
                border.color: window.border
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 0

                    TabBar {
                        id: contentTabs
                        Layout.fillWidth: true
                        padding: 3
                        background: Rectangle { color: "transparent" }
                        CatsTabButton {
                            text: "Biblioteca"
                            activeFill: window.accent
                            inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                            activeInk: window.accentText
                            inactiveInk: window.textMain
                            outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                        }
                        CatsTabButton {
                            text: "Cola (" + player.queueCount + ")"
                            activeFill: window.accent
                            inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                            activeInk: window.accentText
                            inactiveInk: window.textMain
                            outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                        }
                        CatsTabButton {
                            text: "Playlists"
                            activeFill: window.accent
                            inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                            activeInk: window.accentText
                            inactiveInk: window.textMain
                            outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                        }
                        CatsTabButton {
                            text: "Info y letra"
                            activeFill: window.accent
                            inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                            activeInk: window.accentText
                            inactiveInk: window.textMain
                            outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                        }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: window.border }

                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: contentTabs.currentIndex

                        // Biblioteca
                        ColumnLayout {
                            spacing: 9
                            RowLayout {
                                Layout.fillWidth: true
                                TextField {
                                    id: searchField
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 38
                                    placeholderText: "Buscar canción, artista o álbum..."
                                    color: window.textMain
                                    placeholderTextColor: window.muted
                                    selectByMouse: true
                                    background: Rectangle { radius: 10; color: window.cardAlt; border.color: window.border }
                                }
                                Button {
                                    text: "+ Carpeta"
                                    onClicked: folderDialog.open()
                                    contentItem: Text { text: parent.text; color: window.accentText; font.bold: true; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 10; color: window.accent }
                                    Layout.preferredHeight: 38
                                }
                                Button {
                                    text: "+ Archivos"
                                    onClicked: fileDialog.open()
                                    contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 10; color: window.cardAlt; border.color: window.border }
                                    Layout.preferredHeight: 38
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Organizar:"; color: window.muted; font.pixelSize: 12 }
                                ComboBox {
                                    id: sortField
                                    model: ["Título", "Artista", "Álbum", "Fecha del archivo"]
                                    Layout.preferredWidth: 170
                                    onActivated: {
                                        const keys = ["title", "artist", "album", "date"]
                                        trackLibrary.sortBy(keys[currentIndex], sortDirection.checked)
                                    }
                                    contentItem: Text { leftPadding: 9; rightPadding: 24; text: sortField.displayText; color: window.textMain; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                                    background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                                }
                                CheckBox {
                                    id: sortDirection
                                    text: "Ascendente"
                                    checked: true
                                    onToggled: {
                                        const keys = ["title", "artist", "album", "date"]
                                        trackLibrary.sortBy(keys[sortField.currentIndex], checked)
                                    }
                                }
                                Button {
                                    text: "Mezclar"
                                    onClicked: {
                                        player.shuffle = !player.shuffle
                                        if (trackLibrary.count > 1) player.playAt(Math.floor(Math.random() * trackLibrary.count))
                                    }
                                    contentItem: Text { text: parent.text; color: player.shuffle ? window.accent : window.textMain; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                                }
                                Item { Layout.fillWidth: true }
                                Text { text: trackLibrary.count + " canciones · clic derecho para opciones"; color: window.muted; font.pixelSize: 11 }
                            }

                            Rectangle { Layout.fillWidth: true; height: 1; color: window.border }

                            ListView {
                                id: tracksView
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                reuseItems: true
                                model: trackLibrary
                                spacing: 3
                                currentIndex: -1
                                delegate: Rectangle {
                                    required property int index
                                    required property string title
                                    required property string artist
                                    required property string album
                                    required property string url
                                    required property string coverUrl
                                    required property var durationMs
                                    width: tracksView.width
                                    height: visible ? 58 : 0
                                    radius: 12
                                    border.width: player.currentIndex === index ? 1 : 0
                                    border.color: player.currentIndex === index ? window.accent : "transparent"
                                    visible: {
                                        const term = searchField.text.trim().toLowerCase()
                                        return term.length === 0 || title.toLowerCase().includes(term) || artist.toLowerCase().includes(term) || album.toLowerCase().includes(term)
                                    }
                                    color: player.currentIndex === index ? window.selection : (tracksView.currentIndex === index ? window.cardAlt : "transparent")
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 9
                                        anchors.rightMargin: 12
                                        spacing: 10
                                        CircularCover {
                                            Layout.preferredWidth: 42
                                            Layout.preferredHeight: 42
                                            source: coverUrl
                                            ringColor: player.currentIndex === index ? window.accent : window.border
                                            ringWidth: player.currentIndex === index ? 1.5 : 0.7
                                        }
                                        ColumnLayout {
                                            spacing: 2
                                            Layout.fillWidth: true
                                            Text { text: title; color: window.textMain; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: artist + "  •  " + album; color: window.muted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                        }
                                        Text { text: durationMs > 0 ? window.timeText(durationMs) : ""; color: window.muted; font.pixelSize: 10 }
                                        Text { text: player.currentIndex === index && player.playing ? "♫" : ""; color: window.accent; font.pixelSize: 18 }
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                                        onClicked: {
                                            tracksView.currentIndex = index
                                            if (mouse.button === Qt.RightButton) {
                                                trackContextMenu.targetTrackIndex = index
                                                trackContextMenu.popup()
                                            } else if (mouse.button === Qt.MiddleButton) {
                                                if (appSettings.mouseAction("middleClick") === "play") player.playAt(index)
                                                else player.enqueue(index)
                                            }
                                        }
                                        onDoubleClicked: {
                                            if (appSettings.mouseAction("doubleClick") === "queue") player.enqueue(index)
                                            else player.playAt(index)
                                        }
                                        hoverEnabled: true
                                    }
                                }
                                ScrollBar.vertical: ScrollBar { active: true }
                                Label {
                                    anchors.centerIn: parent
                                    visible: trackLibrary.count === 0
                                    text: "Tu biblioteca está vacía\nAñade una carpeta o archivos para comenzar"
                                    color: window.muted
                                    horizontalAlignment: Text.AlignHCenter
                                }
                            }
                        }

                        // Cola de reproducción
                        ColumnLayout {
                            spacing: 10
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: player.queueCount + " / " + player.queueLimit + " canciones en espera"; color: window.muted; font.pixelSize: 12 }
                                Text { visible: player.queueFull; text: "Límite máximo alcanzado"; color: window.accent; font.pixelSize: 11; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Button { text: "Vaciar cola"; enabled: player.queueCount > 0; onClicked: player.clearQueue()
                                    contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border } }
                            }
                            ListView {
                                id: queueView
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                reuseItems: true
                                model: player.queueItems
                                spacing: 4
                                delegate: Rectangle {
                                    id: queueRow
                                    required property int index
                                    required property string title
                                    required property string artist
                                    required property string coverUrl
                                    required property string trackPath
                                    property real dragStartY: 0
                                    property bool wasDropped: false
                                    width: queueView.width
                                    height: 64
                                    radius: 16
                                    z: queueDragArea.drag.active ? 5 : 0
                                    color: queueDragArea.drag.active ? window.selection : window.cardAlt
                                    border.width: queueDragArea.drag.active ? 1 : 0
                                    border.color: window.accent
                                    Drag.active: queueDragArea.drag.active
                                    Drag.source: queueRow
                                    Drag.hotSpot.x: width / 2
                                    Drag.hotSpot.y: height / 2

                                    DropArea {
                                        anchors.fill: parent
                                        onDropped: function(drop) {
                                            if (drop.source && drop.source.trackPath !== queueRow.trackPath) {
                                                drop.source.wasDropped = true
                                                player.moveQueueItemByPath(drop.source.trackPath, queueRow.index)
                                            }
                                            drop.acceptProposedAction()
                                        }
                                    }
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 12
                                        anchors.rightMargin: 10
                                        spacing: 9
                                        Text { text: (queueRow.index + 1) + "."; color: window.accent; font.bold: true; Layout.preferredWidth: 22 }
                                        CircularCover {
                                            Layout.preferredWidth: 42
                                            Layout.preferredHeight: 42
                                            source: queueRow.coverUrl
                                            ringColor: window.border
                                            ringWidth: 0.7
                                        }
                                        ColumnLayout { Layout.fillWidth: true; spacing: 2
                                            Text { text: queueRow.title; color: window.textMain; font.bold: true; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: queueRow.artist; color: window.muted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                                        }
                                        Item {
                                            width: 24; height: 38
                                            Text { anchors.centerIn: parent; text: "⋮⋮"; color: window.muted; font.pixelSize: 17 }
                                            MouseArea {
                                                id: queueDragArea
                                                anchors.fill: parent
                                                drag.target: queueRow
                                                drag.axis: Drag.YAxis
                                                onPressed: {
                                                    queueRow.dragStartY = queueRow.y
                                                    queueRow.wasDropped = false
                                                }
                                                onReleased: {
                                                    queueRow.x = 0
                                                    if (!queueRow.wasDropped)
                                                        queueRow.y = queueRow.dragStartY
                                                    queueRow.wasDropped = false
                                                }
                                                cursorShape: Qt.SizeVerCursor
                                            }
                                        }
                                        Button {
                                            text: "▶"
                                            onClicked: player.playQueueAt(queueRow.index)
                                            background: Rectangle { color: "transparent" }
                                            contentItem: Text { text: parent.text; color: window.accent }
                                        }
                                        Button {
                                            text: "×"
                                            onClicked: player.removeFromQueue(queueRow.index)
                                            background: Rectangle { color: "transparent" }
                                            contentItem: Text { text: parent.text; color: window.muted; font.pixelSize: 18 }
                                        }
                                    }
                                }
                                Label { anchors.centerIn: parent; visible: player.queueCount === 0; text: "La cola está vacía\nReproduce una canción para ver los siguientes temas"; color: window.muted; horizontalAlignment: Text.AlignHCenter }
                            }
                        }

                        // Playlists: tarjetas grandes con portada, nombre y cantidad de canciones.
                        ColumnLayout {
                            spacing: 10
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: "Tus playlists"; color: window.textMain; font.pixelSize: 16; font.bold: true }
                                Item { Layout.fillWidth: true }
                                Button { text: "+ Nueva"; onClicked: newPlaylistDialog.open()
                                    contentItem: Text { text: parent.text; color: window.accentText; font.bold: true; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 11; color: window.accent } }
                            }
                            ListView {
                                id: playlistCardsView
                                Layout.fillWidth: true
                                Layout.preferredHeight: Math.min(250, Math.max(116, playlists.count * 118))
                                clip: true
                                model: playlists
                                spacing: 10
                                delegate: Rectangle {
                                    required property int index
                                    required property string name
                                    required property int trackCount
                                    required property string coverUrl
                                    width: playlistCardsView.width
                                    height: 108
                                    radius: 24
                                    color: playlists.currentName === name ? window.selection : window.cardAlt
                                    border.width: playlists.currentName === name ? 2 : 1
                                    border.color: playlists.currentName === name ? window.accent : window.border
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 16
                                        anchors.rightMargin: 18
                                        spacing: 18
                                        CircularCover {
                                            Layout.preferredWidth: 88
                                            Layout.preferredHeight: 88
                                            source: coverUrl
                                            cornerRadius: 21
                                            ringColor: window.border
                                            ringWidth: 0.7
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3
                                            Text { text: name; color: window.textMain; font.pixelSize: 23; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: trackCount + (trackCount === 1 ? " canción" : " canciones"); color: window.muted; font.pixelSize: 16 }
                                        }
                                        Text { text: playlists.currentName === name ? "●" : "›"; color: window.accent; font.pixelSize: 22 }
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: playlists.currentName = name
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: playlists.currentName + " · " + window.currentPlaylistTracks.length + " canciones"; color: window.muted; font.pixelSize: 12 }
                                Item { Layout.fillWidth: true }
                                Button { text: "Renombrar"; onClicked: renamePlaylistDialog.open()
                                    contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border } }
                                Button { text: "Eliminar"; enabled: playlists.count > 1; onClicked: deletePlaylistDialog.open()
                                    contentItem: Text { text: parent.text; color: window.muted; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border } }
                            }
                            ListView {
                                id: playlistTracksView
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                reuseItems: true
                                model: window.currentPlaylistTracks
                                spacing: 4
                                delegate: Rectangle {
                                    required property int index
                                    required property int libraryIndex
                                    required property string title
                                    required property string artist
                                    required property string coverUrl
                                    width: playlistTracksView.width
                                    height: 52
                                    radius: 14
                                    color: window.cardAlt
                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10
                                        CircularCover {
                                            Layout.preferredWidth: 38
                                            Layout.preferredHeight: 38
                                            source: coverUrl
                                            ringColor: window.border
                                            ringWidth: 0.7
                                        }
                                        ColumnLayout { Layout.fillWidth: true; spacing: 1
                                            Text { text: title; color: window.textMain; font.bold: true; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                                            Text { text: artist; color: window.muted; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                                        }
                                        Button {
                                            text: "▶"
                                            enabled: libraryIndex >= 0
                                            onClicked: if (libraryIndex >= 0) player.playAt(libraryIndex)
                                            background: Rectangle { color: "transparent" }
                                            contentItem: Text { text: parent.text; color: window.accent }
                                        }
                                        Button {
                                            text: "×"
                                            onClicked: playlists.removeTrackAt(index)
                                            background: Rectangle { color: "transparent" }
                                            contentItem: Text { text: parent.text; color: window.muted; font.pixelSize: 18 }
                                        }
                                    }
                                    MouseArea { anchors.fill: parent; z: -1; onDoubleClicked: if (libraryIndex >= 0) player.playAt(libraryIndex) }
                                }
                                Label { anchors.centerIn: parent; visible: window.currentPlaylistTracks.length === 0; text: "Esta playlist está vacía\nAñade canciones con clic derecho desde Biblioteca"; color: window.muted; horizontalAlignment: Text.AlignHCenter }
                            }
                        }

                        // Información y letras
                        ColumnLayout {
                            spacing: 10
                            Text { text: player.currentTitle; color: window.textMain; font.pixelSize: 19; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
                            Text { text: player.currentArtist + "  •  " + player.currentAlbum; color: window.muted; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: player.hasLyrics ? "LETRAS DETECTADAS" : "LETRAS LOCALES"; color: window.accent; font.pixelSize: 10; font.bold: true; font.letterSpacing: 1 }
                                Item { Layout.fillWidth: true }
                                Text { text: player.lyricsSource; color: window.muted; font.pixelSize: 10; elide: Text.ElideRight }
                            }
                            Rectangle { Layout.fillWidth: true; height: 1; color: window.border }
                            TextArea {
                                id: lyricsArea
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                readOnly: true
                                text: player.lyricsText
                                color: window.textMain
                                selectionColor: window.selection
                                wrapMode: TextEdit.WordWrap
                                background: Rectangle { color: window.cardAlt; radius: 10; border.color: window.border }
                            }
                            Text { text: player.currentLyricLine; color: window.accent; font.pixelSize: 13; font.bold: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        }
                    }
                }
            }
        }

        // Barra inferior de reproducción
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 118
            radius: 18
            color: window.card
            border.color: window.border

            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                anchors.topMargin: 10
                anchors.bottomMargin: 10
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: timeText(player.positionMs); color: window.muted; font.pixelSize: 10; Layout.preferredWidth: 38 }
                    Slider {
                        id: progressSlider
                        Layout.fillWidth: true
                        from: 0
                        to: Math.max(1, player.durationMs)
                        value: Math.min(player.positionMs, to)
                        onMoved: player.seek(value)
                        background: Rectangle {
                            x: progressSlider.leftPadding
                            y: progressSlider.topPadding + progressSlider.availableHeight / 2 - height / 2
                            width: progressSlider.availableWidth
                            height: 5
                            radius: 3
                            color: window.border
                            Rectangle {
                                width: progressSlider.visualPosition * parent.width
                                height: parent.height
                                radius: 2
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: window.accent }
                                    GradientStop { position: 1.0; color: window.secondaryAccent }
                                }
                            }
                        }
                        handle: Rectangle {
                            x: progressSlider.leftPadding + progressSlider.visualPosition * (progressSlider.availableWidth - width)
                            y: progressSlider.topPadding + progressSlider.availableHeight / 2 - height / 2
                            width: 16
                            height: 16
                            radius: 8
                            color: window.textMain
                            border.width: 2
                            border.color: window.accent
                        }
                    }
                    Text { text: timeText(player.durationMs); color: window.muted; font.pixelSize: 10; Layout.preferredWidth: 38; horizontalAlignment: Text.AlignRight }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    RowLayout {
                        Layout.preferredWidth: 250
                        Layout.minimumWidth: 185
                        spacing: 10
                        CircularCover {
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                            source: player.currentCoverUrl
                            ringColor: window.border
                            ringWidth: 0.8
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text { text: player.currentTitle; color: window.textMain; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text { text: player.currentArtist; color: window.muted; font.pixelSize: 11; elide: Text.ElideRight; Layout.fillWidth: true }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    RowLayout {
                        spacing: 7
                        Button {
                            text: "Aleat."; checkable: true; checked: player.shuffle
                            onClicked: player.shuffle = checked
                            Layout.preferredHeight: 34
                            contentItem: Text { text: parent.text; color: parent.checked ? window.accent : window.muted; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 10; color: window.cardAlt; border.color: parent.checked ? window.accent : window.border }
                        }
                        Button {
                            text: "|◀"; onClicked: player.previous(); Layout.preferredWidth: 34; Layout.preferredHeight: 36
                            background: Rectangle { radius: 10; color: "transparent" }
                            contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 16; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: "-15s"; onClicked: player.seek(Math.max(0, player.positionMs - 15000)); Layout.preferredWidth: 42; Layout.preferredHeight: 34
                            background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                            contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: player.playing ? "Ⅱ" : "▶"
                            onClicked: player.togglePlayback()
                            Layout.preferredWidth: 48; Layout.preferredHeight: 48
                            background: Rectangle {
                                radius: 24
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: window.accent }
                                    GradientStop { position: 1.0; color: window.secondaryAccent }
                                }
                            }
                            contentItem: Text { text: parent.text; color: window.accentText; font.pixelSize: 21; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: "+15s"; onClicked: player.seek(Math.min(player.durationMs, player.positionMs + 15000)); Layout.preferredWidth: 42; Layout.preferredHeight: 34
                            background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                            contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: "▶|"; onClicked: player.next(); Layout.preferredWidth: 34; Layout.preferredHeight: 36
                            background: Rectangle { radius: 10; color: "transparent" }
                            contentItem: Text { text: parent.text; color: window.textMain; font.pixelSize: 16; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        }
                        Button {
                            text: "Repetir"; checkable: true; checked: player.repeat
                            onClicked: player.repeat = checked
                            Layout.preferredHeight: 34
                            contentItem: Text { text: parent.text; color: parent.checked ? window.accent : window.muted; font.pixelSize: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 10; color: window.cardAlt; border.color: parent.checked ? window.accent : window.border }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    RowLayout {
                        Layout.preferredWidth: 150
                        spacing: 7
                        Text { text: "Vol"; color: window.muted; font.pixelSize: 10; font.bold: true }
                        Slider {
                            id: volumeSlider
                            Layout.fillWidth: true
                            from: 0; to: 1; value: player.volume
                            onMoved: player.volume = value
                            background: Rectangle {
                                x: volumeSlider.leftPadding
                                y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                                width: volumeSlider.availableWidth; height: 4; radius: 2; color: window.border
                                Rectangle { width: volumeSlider.visualPosition * parent.width; height: parent.height; radius: 2; gradient: Gradient { GradientStop { position: 0.0; color: window.accent } GradientStop { position: 1.0; color: window.secondaryAccent } } }
                            }
                            handle: Rectangle {
                                x: volumeSlider.leftPadding + volumeSlider.visualPosition * (volumeSlider.availableWidth - width)
                                y: volumeSlider.topPadding + volumeSlider.availableHeight / 2 - height / 2
                                width: 14; height: 14; radius: 7; color: window.textMain; border.color: window.accent
                            }
                        }
                    }
                }
            }
        }
    }

    // Ajustes centralizados
    Dialog {
        id: settingsDialog
        title: "Configuración de Cats M.S"
        modal: true
        anchors.centerIn: parent
        width: Math.min(760, window.width - 60)
        height: Math.min(720, window.height - 60)
        standardButtons: Dialog.Close

        contentItem: ColumnLayout {
            spacing: 10
            TabBar {
                id: settingsTabs
                Layout.fillWidth: true
                padding: 3
                background: Rectangle { color: "transparent" }
                CatsTabButton {
                    text: "General"
                    activeFill: window.accent
                    inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                    activeInk: window.accentText
                    inactiveInk: window.textMain
                    outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                }
                CatsTabButton {
                    text: "Apariencia"
                    activeFill: window.accent
                    inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                    activeInk: window.accentText
                    inactiveInk: window.textMain
                    outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                }
                CatsTabButton {
                    text: "Atajos"
                    activeFill: window.accent
                    inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                    activeInk: window.accentText
                    inactiveInk: window.textMain
                    outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                }
                CatsTabButton {
                    text: "Ratón"
                    activeFill: window.accent
                    inactiveFill: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.10)
                    activeInk: window.accentText
                    inactiveInk: window.textMain
                    outline: Qt.rgba(window.accent.r, window.accent.g, window.accent.b, 0.34)
                }
            }
            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: settingsTabs.currentIndex

                ColumnLayout {
                    spacing: 12
                    Label { text: "Biblioteca y reproducción"; color: window.textMain; font.pixelSize: 17; font.bold: true }
                    Label { text: "La biblioteca y las playlists se guardan automáticamente en la configuración de Cats M.S. Los archivos de audio permanecen en sus carpetas originales."; color: window.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    Rectangle { Layout.fillWidth: true; height: 1; color: window.border }
                    Label { text: "Motor de audio: GStreamer"; color: window.textMain }
                    Label { text: "Los formatos reproducibles dependen de los complementos de GStreamer instalados en Linux."; color: window.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    Item { Layout.fillHeight: true }
                }

                ColumnLayout {
                    spacing: 12
                    Label { text: "Tema visual"; color: window.textMain; font.pixelSize: 17; font.bold: true }
                    ComboBox {
                        id: themeSelector
                        Layout.fillWidth: true
                        model: appSettings.themes
                        currentIndex: Math.max(0, appSettings.themes.indexOf(appSettings.theme))
                        onActivated: appSettings.theme = currentText
                        contentItem: Text { leftPadding: 9; rightPadding: 24; text: themeSelector.displayText; color: window.textMain; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: window.border }
                    Label { text: "Personalización"; color: window.textMain; font.pixelSize: 15; font.bold: true }
                    Button {
                        text: "Elegir fondo personalizado…"
                        Layout.fillWidth: true
                        onClicked: backgroundFileDialog.open()
                        contentItem: Text { text: parent.text; color: window.textMain; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                    }
                    Label {
                        text: appSettings.backgroundImage.toString() !== "" ? "Fondo personalizado activo" : "Sin fondo personalizado"
                        color: window.muted; font.pixelSize: 11
                    }
                    Button {
                        text: "Elegir color principal…"
                        Layout.fillWidth: true
                        onClicked: primaryColorDialog.open()
                        contentItem: Text { text: parent.text; color: window.textMain; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 11; color: window.cardAlt; border.color: window.border }
                    }
                    Button {
                        text: "Elegir segundo color…"
                        Layout.fillWidth: true
                        onClicked: secondaryColorDialog.open()
                        contentItem: Text { text: parent.text; color: window.textMain; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 11; color: window.cardAlt; border.color: window.border }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Rectangle { width: 25; height: 25; radius: 13; color: window.accent; border.color: window.textMain }
                        Rectangle { width: 25; height: 25; radius: 13; color: window.secondaryAccent; border.color: window.textMain }
                        Label { text: "Dos colores combinados"; color: window.muted; font.pixelSize: 11 }
                    }
                    Label { text: "Transparencia de paneles: " + Math.round(appSettings.panelOpacity * 100) + "%"; color: window.textMain; font.pixelSize: 12 }
                    Slider {
                        id: panelOpacitySlider
                        Layout.fillWidth: true
                        from: 0.35
                        to: 1.0
                        stepSize: 0.05
                        value: appSettings.panelOpacity
                        onMoved: appSettings.setPanelOpacity(value)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "Más transparente"; color: window.muted; font.pixelSize: 10 }
                        Item { Layout.fillWidth: true }
                        Label { text: "Más opaco"; color: window.muted; font.pixelSize: 10 }
                        Button {
                            text: "Restablecer"
                            onClicked: appSettings.resetCustomAppearance()
                            contentItem: Text { text: parent.text; color: window.muted; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 8; color: window.cardAlt; border.color: window.border }
                        }
                    }
                    Label { text: "El segundo color se usa en la onda y en los controles de progreso. El fondo, los dos colores y la transparencia se guardan para la próxima sesión."; color: window.muted; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    Item { Layout.fillHeight: true }
                }

                ColumnLayout {
                    spacing: 8
                    Label { text: "Atajos de teclado"; color: window.textMain; font.pixelSize: 17; font.bold: true }
                    Label { text: "Edita una combinación y pulsa Enter o sal del campo para guardarla."; color: window.muted; font.pixelSize: 11 }
                    Repeater {
                        model: [
                            {label: "Reproducir / pausar", key: "playPause"},
                            {label: "Canción anterior", key: "previous"},
                            {label: "Siguiente canción", key: "next"},
                            {label: "Retroceder 15 segundos", key: "seekBack"},
                            {label: "Avanzar 15 segundos", key: "seekForward"},
                            {label: "Añadir archivos", key: "openFiles"},
                            {label: "Añadir carpeta", key: "openFolder"},
                            {label: "Buscar", key: "focusSearch"},
                            {label: "Activar aleatorio", key: "shuffle"},
                            {label: "Activar repetición", key: "repeat"},
                            {label: "Agregar a cola", key: "enqueueSelected"},
                            {label: "Agregar después", key: "enqueueNext"},
                            {label: "Reproducir selección", key: "playSelected"},
                            {label: "Agregar a playlist", key: "addToPlaylist"}
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Label { text: modelData.label; color: window.textMain; Layout.fillWidth: true }
                            TextField {
                                Layout.preferredWidth: 190
                                text: appSettings.shortcutRevision >= 0 ? appSettings.shortcut(modelData.key) : ""
                                color: window.textMain
                                background: Rectangle { radius: 7; color: window.cardAlt; border.color: window.border }
                                onEditingFinished: appSettings.setShortcut(modelData.key, text)
                            }
                        }
                    }
                }

                ColumnLayout {
                    spacing: 12
                    Label { text: "Acciones del ratón"; color: window.textMain; font.pixelSize: 17; font.bold: true }
                    Label { text: "Doble clic en una canción"; color: window.textMain }
                    ComboBox {
                        id: doubleClickAction
                        Layout.fillWidth: true
                        model: ["Reproducir", "Agregar a cola"]
                        currentIndex: appSettings.mouseAction("doubleClick") === "queue" ? 1 : 0
                        onActivated: appSettings.setMouseAction("doubleClick", currentIndex === 1 ? "queue" : "play")
                        contentItem: Text { leftPadding: 9; rightPadding: 24; text: doubleClickAction.displayText; color: window.textMain; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                    }
                    Label { text: "Clic central en una canción"; color: window.textMain }
                    ComboBox {
                        id: middleClickAction
                        Layout.fillWidth: true
                        model: ["Agregar a cola", "Reproducir"]
                        currentIndex: appSettings.mouseAction("middleClick") === "play" ? 1 : 0
                        onActivated: appSettings.setMouseAction("middleClick", currentIndex === 1 ? "play" : "queue")
                        contentItem: Text { leftPadding: 9; rightPadding: 24; text: middleClickAction.displayText; color: window.textMain; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 9; color: window.cardAlt; border.color: window.border }
                    }
                    Item { Layout.fillHeight: true }
                }
            }
        }
    }

    FileDialog {
        id: backgroundFileDialog
        title: "Elegir imagen de fondo"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Imágenes (*.png *.jpg *.jpeg *.webp)", "Todos los archivos (*)"]
        onAccepted: appSettings.setBackgroundImage(selectedFile)
    }

    ColorDialog {
        id: primaryColorDialog
        title: "Elegir color principal"
        selectedColor: window.accent
        onAccepted: appSettings.setCustomAccentColor(selectedColor.toString())
    }

    ColorDialog {
        id: secondaryColorDialog
        title: "Elegir segundo color"
        selectedColor: window.secondaryAccent
        onAccepted: appSettings.setCustomSecondaryColor(selectedColor.toString())
    }

    Menu {
        id: trackContextMenu
        property int targetTrackIndex: -1
        MenuItem {
            text: "Reproducir ahora"
            onTriggered: {
                if (trackContextMenu.targetTrackIndex >= 0)
                    player.playAt(trackContextMenu.targetTrackIndex)
            }
        }
        MenuItem {
            text: "Agregar a cola"
            onTriggered: {
                if (trackContextMenu.targetTrackIndex >= 0)
                    player.enqueue(trackContextMenu.targetTrackIndex)
            }
        }
        MenuItem {
            text: "Agregar después"
            onTriggered: {
                if (trackContextMenu.targetTrackIndex >= 0)
                    player.enqueueNext(trackContextMenu.targetTrackIndex)
            }
        }
        MenuSeparator { }
        MenuItem {
            text: "Agregar a playlist…"
            onTriggered: {
                addTrackToPlaylistDialog.targetTrackIndex = trackContextMenu.targetTrackIndex
                addTrackToPlaylistDialog.open()
            }
        }
    }

    Dialog {
        id: addTrackToPlaylistDialog
        property int targetTrackIndex: -1
        title: "Agregar canción a playlist"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ColumnLayout {
            spacing: 10
            Label { text: "Selecciona la playlist de destino:"; color: window.textMain }
            ComboBox {
                id: contextPlaylistSelector
                Layout.preferredWidth: 330
                model: playlists.names
                currentIndex: Math.max(0, playlists.names.indexOf(playlists.currentName))
            }
        }
        onAccepted: {
            if (targetTrackIndex >= 0 && contextPlaylistSelector.currentText !== "") {
                if (!playlists.addTrackToPlaylist(targetTrackIndex, contextPlaylistSelector.currentText))
                    playlistMessageDialog.open()
            }
        }
    }

    Dialog {
        id: newPlaylistDialog
        title: "Crear playlist"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        TextField { id: newPlaylistName; placeholderText: "Nombre de la playlist"; width: 320; onAccepted: newPlaylistDialog.accept() }
        onAccepted: {
            if (!playlists.createPlaylist(newPlaylistName.text)) playlistMessageDialog.open()
            newPlaylistName.clear()
        }
    }

    Dialog {
        id: renamePlaylistDialog
        title: "Renombrar playlist"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        TextField { id: renamedPlaylistName; text: playlists.currentName; width: 320 }
        onOpened: renamedPlaylistName.text = playlists.currentName
        onAccepted: {
            if (!playlists.renameCurrent(renamedPlaylistName.text)) playlistMessageDialog.open()
        }
    }

    Dialog {
        id: deletePlaylistDialog
        title: "Eliminar playlist"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Yes | Dialog.No
        Label { text: "¿Eliminar la playlist '" + playlists.currentName + "'?"; color: window.textMain }
        onAccepted: playlists.deleteCurrent()
    }

    Dialog {
        id: playlistMessageDialog
        title: "Playlist"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok
        Label { text: "No se pudo completar la operación. Comprueba el nombre y vuelve a intentarlo."; color: window.textMain; wrapMode: Text.WordWrap }
    }

    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("playPause") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.togglePlayback() }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("previous") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.previous() }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("next") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.next() }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("seekBack") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.seek(Math.max(0, player.positionMs - 15000)) }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("seekForward") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.seek(Math.min(player.durationMs, player.positionMs + 15000)) }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("openFiles") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: fileDialog.open() }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("openFolder") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: folderDialog.open() }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("focusSearch") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: { contentTabs.currentIndex = 0; searchField.forceActiveFocus() } }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("shuffle") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.shuffle = !player.shuffle }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("repeat") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible; onActivated: player.repeat = !player.repeat }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("enqueueSelected") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible && tracksView.currentIndex >= 0; onActivated: player.enqueue(tracksView.currentIndex) }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("enqueueNext") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible && tracksView.currentIndex >= 0; onActivated: player.enqueueNext(tracksView.currentIndex) }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("playSelected") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible && tracksView.currentIndex >= 0; onActivated: player.playAt(tracksView.currentIndex) }
    Shortcut { sequence: appSettings.shortcutRevision >= 0 ? appSettings.shortcut("addToPlaylist") : ""; context: Qt.ApplicationShortcut; enabled: !settingsDialog.visible && tracksView.currentIndex >= 0; onActivated: { playlists.addTrackToCurrent(tracksView.currentIndex); contentTabs.currentIndex = 2 } }

    Connections {
        target: player
        function onPlaybackError(message) {
            errorDialog.message = message
            errorDialog.open()
        }
        function onPlayingChanged() {
            if (!player.playing) heroCover.scale = 1.0
        }
    }

    Dialog {
        id: errorDialog
        property string message: ""
        title: "Error de reproducción"
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.Ok
        Label { text: errorDialog.message; color: window.textMain; wrapMode: Text.WordWrap; width: 380 }
    }
}

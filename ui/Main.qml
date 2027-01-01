import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: win
    required property var languagePrefs
    required property var session
    required property var book
    required property var trading
    property string initialLink: ""
    readonly property bool activeMarket: session.marketIndex >= 0
    readonly property string currentQuestion: session.markets[session.marketIndex] || ""
    readonly property string currentOutcome: session.outcomes[session.outcomeIndex] || ""
    readonly property string stateName: session.loading ? "loading" : book.state
    readonly property bool compact: width < 670
    readonly property bool wide: width >= 800
    readonly property color stateColor: stateName === "live" ? "#44dea6"
        : stateName === "idle" ? "#9d909d" : stateName === "error" ? "#ff8392" : "#f1bd68"

    width: Math.min(1220, Screen.desktopAvailableWidth - 60)
    height: Math.min(848, Screen.desktopAvailableHeight - 80)
    minimumWidth: 380
    minimumHeight: 520
    visibility: Window.Maximized
    color: "#141115"
    title: activeMarket ? currentQuestion + " · " + currentOutcome : qsTr("Стакан заявок")
    font.family: languagePrefs.code === "zh-CN"
        ? (Qt.platform.os === "windows" ? "Microsoft YaHei UI" : Qt.platform.os === "osx" ? "PingFang SC" : "Noto Sans CJK SC")
        : (Qt.platform.os === "windows" ? "Segoe UI" : Qt.platform.os === "osx" ? "Helvetica Neue" : "Noto Sans")
    palette.window: "#251f27"
    palette.windowText: "#f1e8ef"
    palette.text: "#f1e8ef"
    palette.base: "#1f1b21"
    palette.highlight: "#854862"

    function submit() {
        const input = link.text.trim()
        if (!input) {
            link.forceActiveFocus()
            return
        }
        link.text = input
        body.forceActiveFocus()
        link.cursorPosition = 0
        link.deselect()
        session.open(input)
    }
    function pasteLink() {
        link.forceActiveFocus()
        if (!link.canPaste)
            return
        link.selectAll()
        link.paste()
        if (link.selectedText || !link.acceptableInput)
            return
        submit()
    }
    function revert() {
        session.cancel()
        link.text = session.activeLink
        link.cursorPosition = 0
        if (activeMarket)
            body.forceActiveFocus()
        else
            link.forceActiveFocus()
    }
    Component.onCompleted: {
        link.text = initialLink
        if (initialLink)
            submit()
        else
            link.forceActiveFocus()
        if (!languagePrefs.chosen)
            Qt.callLater(languageDialog.open)
        else if (trading.firstRun)
            Qt.callLater(panel.settings)
    }
    onClosing: close => {
        if (["place", "cancel", "replace"].includes(trading.task))
            close.accepted = false
    }
    Popup {
        id: languageDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(358, parent.width - 30)
        height: 150
        modal: true
        focus: true
        closePolicy: Popup.NoAutoClose
        padding: 22
        background: Rectangle { radius: 14; color: "#241e24"; border.color: "#493943" }
        Overlay.modal: Rectangle { color: "#ac0e0a0e" }
        contentItem: ColumnLayout {
            spacing: 16
            Text {
                Layout.alignment: Qt.AlignHCenter
                text: "Язык  /  Language  /  语言"
                color: "#f7eef2"
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }
            LanguageChoice {
                objectName: "firstLanguage"
                languagePrefs: win.languagePrefs
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                onPicked: {
                    languageDialog.close()
                    if (win.trading.firstRun) Qt.callLater(panel.settings)
                    else link.forceActiveFocus()
                }
            }
        }
    }
    TradePanel {
        id: panel
        languagePrefs: win.languagePrefs
        session: win.session
        book: win.book
        trading: win.trading
    }
    Shortcut {
        enabled: !panel.visible && !languageDialog.visible
        sequence: "Ctrl+L"
        onActivated: { link.forceActiveFocus(); link.selectAll() }
    }
    Shortcut {
        sequences: [StandardKey.Paste]
        enabled: !panel.visible && !languageDialog.visible && !link.activeFocus
        onActivated: win.pasteLink()
    }
    Shortcut {
        enabled: !panel.visible && !languageDialog.visible
        sequence: "Ctrl+R"
        onActivated: {
            if (win.activeMarket && link.text === win.session.activeLink)
                win.session.reconnect()
            else
                win.submit()
        }
    }

    ColumnLayout {
        id: body
        anchors.fill: parent
        anchors.margins: win.compact ? 14 : 22
        anchors.topMargin: 8
        anchors.bottomMargin: 14
        spacing: win.compact ? 8 : 10

        RowLayout {
            Layout.fillWidth: true
            spacing: win.width < 500 ? 5 : 10
            Text {
                objectName: "appVersion"
                text: "v" + Qt.application.version
                font.pixelSize: 12
                font.family: "Hack"
                color: "#a2909c"
            }
            Item { Layout.fillWidth: true }
            Rectangle {
                objectName: "streamStatus"
                implicitWidth: 7
                implicitHeight: 7
                radius: 4
                color: win.stateColor
                Accessible.name: win.stateName === "live" ? qsTr("Онлайн")
                    : qsTranslate("Backend", win.book.message)
            }
            Text {
                objectName: "balanceLabel"
                Layout.minimumWidth: 0
                Layout.maximumWidth: Math.max(130, win.width - 190)
                color: win.trading.balance ? "#f4eaf0" : "#bbaab6"
                font.pixelSize: win.width < 510 ? 13 : 14
                font.weight: Font.DemiBold
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 10
                elide: Text.ElideRight
                readonly property string funds: {
                    if (!win.trading.balance) return "—"
                    const parts = win.trading.balance.split(".")
                    const fraction = (parts[1] || "").replace(/0+$/, "").padEnd(2, "0")
                    return parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, " ") + qsTr(",") + fraction
                }
                text: (win.width < 500 ? "" : qsTr("Баланс  ")) + funds + " pUSD"
            }
            ActionButton {
                glyph: "refresh"
                hint: qsTr("Обновить стакан  ·  Ctrl+R")
                visible: win.activeMarket
                onClicked: win.session.reconnect()
            }
            ActionButton {
                objectName: "settingsButton"
                glyph: "settings"
                hint: qsTr("Настройки и заявки")
                ink: win.trading.wallet ? "#47deb2" : "#cbc0ca"
                onClicked: panel.settings()
                Rectangle {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    width: 7; height: 7; radius: 4
                    visible: win.trading.uncertain || (!win.trading.success && !!win.trading.message)
                    color: "#ffb66c"
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            TextField {
                id: link
                objectName: "marketUrl"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredHeight: 44
                leftPadding: 43
                rightPadding: clearButton.visible ? 42 : 12
                placeholderText: qsTr("Ссылка на рынок")
                placeholderTextColor: "#9d8e9b"
                color: "#eae1e8"
                font.pixelSize: 14
                maximumLength: 4096
                // Refuse private keys and unrelated clipboard text before showing them.
                validator: RegularExpressionValidator {
                    regularExpression: /\s*(?:https?:\/\/|(?:www\.)?polymarket\.com\/).*/i
                }
                selectByMouse: true
                clip: true
                Accessible.name: qsTr("Ссылка на Polymarket")
                Keys.priority: Keys.BeforeItem
                Keys.onPressed: event => {
                    if (event.matches(StandardKey.Paste)) {
                        event.accepted = true
                        win.pasteLink()
                    } else if (event.key === Qt.Key_Escape) {
                        event.accepted = true
                        win.revert()
                    }
                }
                onAccepted: win.submit()
                onTextEdited: {
                    if (win.session.loading || win.session.error)
                        win.session.cancel()
                }
                background: Rectangle {
                    radius: 9
                    color: "#211c22"
                    border.color: win.session.error ? "#de7382" : link.activeFocus ? "#c887a1" : "#433743"
                    Glyph { anchors.left: parent.left; anchors.leftMargin: 14; anchors.verticalCenter: parent.verticalCenter; name: "link" }
                }
            }
            ActionButton {
                objectName: "submitButton"
                Layout.preferredHeight: 44
                Layout.preferredWidth: win.compact ? 114 : 133
                primary: true
                readonly property bool pasteMode: !link.text.trim()
                text: win.session.loading ? qsTr("Отмена") : pasteMode ? qsTr("Вставить") : qsTr("Открыть")
                glyph: win.session.loading ? "close" : pasteMode ? "paste" : "open"
                onClicked: {
                    if (win.session.loading) win.revert()
                    else if (pasteMode) win.pasteLink()
                    else win.submit()
                }
            }
        }

        Rectangle {
            visible: !!win.session.error
            Layout.fillWidth: true
            implicitHeight: errorLabel.implicitHeight + 20
            radius: 7
            color: "#311e2a"
            Text {
                id: errorLabel
                objectName: "openError"
                anchors { left: parent.left; leftMargin: 12; right: dismiss.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                color: "#ffafba"
                font.pixelSize: 13
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTranslate("Backend", win.session.error) + (win.activeMarket ? qsTr(" Открыт предыдущий стакан.") : "")
            }
            ActionButton {
                id: dismiss
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                glyph: "close"
                hint: qsTr("Закрыть")
                onClicked: win.revert()
            }
        }

        StartPanel {
            visible: !win.activeMarket
            loading: win.session.loading
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
        MarketPicker {
            visible: win.activeMarket
            session: win.session
            compact: win.compact
            Layout.fillWidth: true
        }
        Item {
            id: workspace
            visible: win.activeMarket
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            Layout.minimumHeight: 0
            readonly property int gap: win.width >= 1060 ? 16 : 10
            // Keep a single tape alive across resizes, including its paused view.
            readonly property bool besideBook: win.wide ? width >= 980 : width >= 320 + gap + 235
            readonly property int ordersWidth: !win.wide ? 0
                : Math.max(355, Math.min(480, Math.round(width * (besideBook ? 0.295 : 0.35))))
            readonly property int tapeWidth: tape.collapsed ? 32
                : win.wide ? Math.max(238, Math.min(370, Math.round(width * 0.24)))
                : Math.max(235, Math.round(width * 0.39))
            readonly property int tapeHeight: tape.collapsed ? 34
                : Math.min(win.wide ? 310 : 232, Math.round(height * (win.wide ? 0.44 : 0.4)))

            Book {
                id: depth
                objectName: "orderBook"
                width: Math.max(0, workspace.width
                    - (win.wide ? workspace.ordersWidth + workspace.gap : 0)
                    - (workspace.besideBook ? workspace.tapeWidth + workspace.gap : 0))
                height: Math.max(0, workspace.height
                    - (!win.wide && !workspace.besideBook ? workspace.tapeHeight + workspace.gap : 0))
                onLevelChosen: (side, cents) => {
                    if (!win.session.loading && !win.session.error)
                        panel.order(side, cents)
                    else if (win.session.error)
                        win.revert()
                }
                book: win.book
                trading: win.trading
                compact: width < 620
            }
            TradeTape {
                id: tape
                objectName: "tradeTape"
                book: win.book
                sideDock: workspace.besideBook
                x: sideDock || win.wide ? depth.width + workspace.gap : 0
                y: sideDock ? 0 : workspace.height - height
                width: sideDock ? workspace.tapeWidth : win.wide ? workspace.ordersWidth : workspace.width
                height: sideDock ? workspace.height : workspace.tapeHeight
            }
            OrdersPanel {
                visible: win.wide
                x: workspace.width - width
                width: workspace.ordersWidth
                height: workspace.besideBook ? workspace.height : Math.max(0, tape.y - workspace.gap)
                trading: win.trading
                session: win.session
                book: win.book
                onSettingsRequested: panel.settings()
                onEditRequested: order => panel.editOrder(order, false)
                onCancelRequested: order => panel.withdraw(order, false)
            }
        }
    }
    // Outside TextField's clip area to keep the delete button fixed while scrolling text.
    ActionButton {
        id: clearButton
        x: body.x + link.parent.x + link.x + link.width - width - 5
        y: body.y + link.parent.y + link.y + (link.height - height) / 2
        glyph: "close"
        hint: qsTr("Очистить поле")
        visible: link.text.length > 0
        onClicked: { win.session.cancel(); link.clear(); link.forceActiveFocus() }
    }
}

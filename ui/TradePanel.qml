pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "OutcomeStyle.js" as OutcomeStyle

Popup {
    id: root
    required property var languagePrefs
    required property var session
    required property var book
    required property var trading
    property string page: "settings"
    property string asset: ""
    property string side: "BUY"
    property var cancelItem: ({})
    property var original: null
    property bool fromList: false
    property bool fromOrder: false
    readonly property bool buying: side === "BUY"
    readonly property bool reading: trading.task === "list"
    readonly property bool busy: !!trading.task && !reading
    readonly property bool replacing: original !== null
    readonly property bool unchanged: {
        if (!replacing) return true
        if (!trading.ordersReady) return false
        return trading.orders.some(o => o.orderId === original.orderId && o.editable
            && o.side === original.side && o.price === original.price
            && o.size === original.size && o.matched === original.matched)
    }
    readonly property bool connected: !!trading.wallet
    readonly property bool hasMarket: session.marketIndex >= 0
    readonly property string question: session.markets[session.marketIndex] || ""
    readonly property string outcome: session.outcomes[session.outcomeIndex] || ""
    readonly property real minimum: book.minimum || session.minimum
    readonly property bool current: asset !== "" && asset === book.tokenId && !book.stale && book.hasSnapshot
    readonly property string opTitle: ({
        settings: qsTr("Настройки"), orders: qsTr("Мои заявки"), edit: replacing ? qsTr("Изменить заявку") : qsTr("Лимитная заявка"),
        confirm: replacing ? qsTr("Подтвердите замену") : qsTr("Подтвердите заявку"), cancel: qsTr("Снять заявку?"), receipt: qsTr("Результат"),
        forget: qsTr("Удалить ключ?")
    })[page] || ""
    readonly property color accent: buying ? "#48dfb0" : "#ff8797"
    readonly property real notional: Number(price.text.replace(",", ".")) * Number(sizeInput.text.replace(",", ".")) / 100
    readonly property string total: notional > 0 ? qsTr("%1 $").arg(amount(notional, 6)) : "—"

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(442, parent.width - 22)
    height: Math.min(parent.height - 26, stack.implicitHeight + 2 * padding)
    padding: width < 380 ? 15 : 21
    modal: true
    focus: true
    closePolicy: busy ? Popup.NoAutoClose : Popup.CloseOnEscape
    background: Rectangle { radius: 15; color: "#241f26"; border.color: "#4d404d" }
    Overlay.modal: Rectangle { color: "#b00a080b" }

    function amount(n, digits) {
        return Number(n).toFixed(digits).replace(/(\.\d*?[1-9])0+$|\.0+$/, "$1").replace(".", qsTr(","))
    }
    function settings() {
        fromOrder = false
        original = null
        showAccount()
        open()
    }
    function showAccount() {
        page = "settings"
        address.text = trading.wallet || trading.savedWallet
        secret.clear()
        sessionKey.checked = false
    }
    function order(direction, cents) {
        if (busy) return
        trading.reset()
        original = null
        fromList = false
        fromOrder = true
        asset = book.tokenId
        side = direction
        price.text = cents > 0 ? amount(cents, 2) : ""
        sizeInput.clear()
        postOnly.checked = true
        page = "edit"
        open()
        if (price.text) sizeInput.forceActiveFocus()
        else price.forceActiveFocus()
    }
    function copyOrder(row) {
        // Freeze the values shown for review while the order list keeps updating.
        return { orderId: row.orderId, side: row.side, size: row.size,
                 matched: row.matched, price: row.price }
    }
    function editOrder(row, inList) {
        if (busy || !connected || !trading.ordersReady || !row.editable
                || !book.hasSnapshot || book.stale || trading.uncertain) return
        trading.reset()
        fromOrder = false
        fromList = inList
        original = copyOrder(row)
        asset = session.asset
        side = original.side
        price.text = amount(Number(original.price) * 100, 2)
        const remaining = Number(original.size) - Number(original.matched)
        sizeInput.text = Math.abs(remaining * 100 - Math.round(remaining * 100)) < 1e-7
            ? amount(remaining, 2) : ""
        postOnly.checked = true
        page = "edit"
        if (!visible) open()
        price.forceActiveFocus()
        price.selectAll()
    }
    function withdraw(row, inList) {
        if (busy || !connected || !trading.ordersReady) return
        trading.reset()
        fromList = inList
        original = null
        asset = session.asset
        cancelItem = copyOrder(row)
        page = "cancel"
        if (!visible) open()
    }
    function showOrders() {
        original = null
        page = "orders"
        asset = session.asset
        trading.refresh()
    }
    function review() {
        if (!connected) {
            showAccount()
            return
        }
        const ready = replacing
            ? trading.prepareChange(asset, original, price.text, sizeInput.text, postOnly.checked)
            : trading.prepare(asset, side, price.text, sizeInput.text, postOnly.checked)
        if (ready)
            page = "confirm"
    }
    onPageChanged: scroll.contentY = 0
    onClosed: {
        secret.clear()
        trading.skip()
        trading.reset()
        address.clear()
        fromOrder = false
        original = null
        fromList = false
        cancelItem = ({})
    }
    Connections {
        target: root.trading
        function onFinished(op, success) {
            if (op === "connect" && !success && !root.visible) root.settings()
            if (op === "place" || op === "cancel" || op === "replace") root.page = "receipt"
            if (op === "forget") root.showAccount()
        }
    }

    component Copy: Text {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        textFormat: Text.PlainText
        color: "#c9bac6"
        font.pixelSize: 13
        wrapMode: Text.Wrap
    }
    component Field: TextField {
        id: field
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredHeight: 40
        padding: 10
        selectByMouse: true
        clip: true
        font.pixelSize: 14
        color: "#f3ebf2"
        placeholderTextColor: "#a393a0"
        background: Rectangle {
            radius: 7
            color: "#171419"
            border.color: field.activeFocus ? "#da87a7" : "#50414c"
        }
    }
    component Primary: ActionButton {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredHeight: 40
        primary: true
        enabled: !root.busy
    }
    component Rule: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: "#443743"
    }
    contentItem: Flickable {
        id: scroll
        contentHeight: stack.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { width: 5 }
        ColumnLayout {
            id: stack
            width: scroll.width
            spacing: 11
            RowLayout {
                Layout.fillWidth: true
                Copy {
                    text: root.opTitle
                    font.pixelSize: 20
                    font.weight: Font.DemiBold
                    color: "#f7eff5"
                }
                ActionButton {
                    objectName: "closePanel"
                    glyph: "close"
                    hint: qsTr("Закрыть")
                    enabled: !root.busy
                    onClicked: root.close()
                }
            }

            ColumnLayout {
                visible: root.page === "settings"
                Layout.fillWidth: true
                spacing: 9
                RowLayout {
                    Layout.fillWidth: true
                    Copy {
                        text: qsTr("Язык")
                        font.weight: Font.DemiBold
                    }
                    LanguageChoice {
                        objectName: "settingsLanguage"
                        languagePrefs: root.languagePrefs
                        Layout.preferredWidth: Math.min(256, root.width - 118)
                    }
                }
                Rule { Layout.topMargin: 2; Layout.bottomMargin: 2 }
                Copy {
                    text: root.connected ? qsTr("Кошелёк подключён") : qsTr("Подключение кошелька")
                    color: root.connected ? "#51dfb1" : "#d8cbd5"
                    font.weight: Font.DemiBold
                }
                Copy {
                    visible: !root.trading.installed
                    text: root.trading.bundledWorker
                        ? qsTr("Торговый модуль не найден. Переустановите полную версию приложения.")
                        : qsTr("Для подписи заявок нужен официальный SDK Polymarket 0.24.0. Установка через uv в отдельное окружение.")
                }
                Copy { text: qsTr("Адрес кошелька из профиля Polymarket") }
                Field {
                    id: address
                    objectName: "walletAddress"
                    placeholderText: "0x…"
                    readOnly: root.connected || !!root.trading.savedWallet || root.busy
                    font.family: "Hack"
                    font.pixelSize: 13
                    // Do not truncate a mistakenly pasted key into a wallet address.
                    validator: RegularExpressionValidator { regularExpression: /(0x[0-9a-fA-F]{0,40})?/ }
                }
                Copy {
                    visible: !root.connected
                    text: root.trading.savedWallet ? qsTr("Новый ключ для замены (необязательно)") : qsTr("Приватный ключ подписанта")
                }
                Field {
                    id: secret
                    objectName: "signingKey"
                    visible: !root.connected
                    enabled: !root.busy && root.trading.installed
                    echoMode: TextInput.Password
                    passwordMaskDelay: 0
                    passwordCharacter: "•"
                    inputMethodHints: Qt.ImhHiddenText | Qt.ImhSensitiveData | Qt.ImhNoPredictiveText
                    placeholderText: root.trading.savedWallet ? qsTr("Использовать сохранённый ключ") : qsTr("0x…  ·  Скрытый ввод")
                    onAccepted: if (enabled && address.acceptableInput && address.text.length === 42) loginButton.clicked()
                }
                CheckBox {
                    id: sessionKey
                    objectName: "isSessionKey"
                    visible: !root.connected && root.trading.installed && (!root.trading.savedWallet || !!secret.text)
                    enabled: !root.busy
                    text: qsTr("Сессионный ключ с доступом к CLOB")
                    font.pixelSize: 13
                    palette.windowText: "#eee4ec"
                    palette.text: "#eee4ec"
                    palette.buttonText: "#eee4ec"
                    padding: 0
                }
                Copy {
                    visible: !root.connected && root.trading.installed
                    text: qsTr("Ключ EVM сохранится в системном хранилище. Сессионному ключу нужно разрешение на торговлю. Не вводите seed-фразу.")
                }
                Copy {
                    visible: root.connected && root.trading.sessionOnly
                    text: qsTr("Ключ доступен только до выхода. Проверьте системное хранилище паролей.")
                    color: "#ffc481"
                }
                Primary {
                    visible: !root.trading.installed && !root.trading.bundledWorker
                    objectName: "installSdk"
                    text: qsTr("Установить торговый модуль")
                    onClicked: root.trading.setup()
                }
                Primary {
                    id: loginButton
                    visible: !root.connected && root.trading.installed
                    objectName: "loginButton"
                    text: !root.trading.savedWallet ? qsTr("Войти и сохранить ключ") : secret.text ? qsTr("Войти и заменить ключ") : qsTr("Войти")
                    onClicked: {
                        root.trading.login(address.text, secret.text, sessionKey.checked)
                        secret.clear()
                    }
                }
                Primary {
                    visible: root.connected && root.fromOrder && root.current
                    text: qsTr("Вернуться к заявке")
                    onClicked: root.page = "edit"
                }
                Primary {
                    visible: root.connected && root.hasMarket
                    objectName: "openOrders"
                    text: qsTr("Заявки по выбранному исходу")
                    onClicked: root.showOrders()
                }
                Copy {
                    visible: root.connected
                    text: qsTr("После выхода открытые заявки останутся на бирже.")
                }
                RowLayout {
                    Layout.fillWidth: true
                    visible: root.connected || !!root.trading.savedWallet
                    ActionButton {
                        visible: root.connected
                        enabled: !root.busy
                        text: qsTr("Выйти")
                        onClicked: {
                            root.trading.logout()
                            root.showAccount()
                        }
                    }
                    Item { Layout.fillWidth: true }
                    ActionButton {
                        text: qsTr("Удалить ключ")
                        ink: "#ff8999"
                        visible: !!root.trading.savedWallet
                        enabled: !root.busy
                        onClicked: root.page = "forget"
                    }
                }
                ActionButton {
                    objectName: "skipLogin"
                    visible: !root.connected
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("Только просмотр")
                    enabled: !root.busy
                    onClicked: { root.trading.logout(); root.close() }
                }
            }
            Copy {
                visible: root.page === "forget"
                text: qsTr("Удалить ключ из системного хранилища и выйти? Открытые заявки на бирже останутся активными.")
            }

            ColumnLayout {
                visible: root.page !== "settings" && root.page !== "forget"
                spacing: 5
                Layout.fillWidth: true
                Copy { text: root.question; font.pixelSize: 15; font.weight: Font.Medium; color: "#f3eaf1" }
                Copy {
                    text: qsTr("Исход  ·  %1").arg(root.outcome)
                    color: OutcomeStyle.ink(root.outcome, "#e2b2c7")
                    font.weight: Font.DemiBold
                }
                Rule { Layout.topMargin: 5 }
            }
            ColumnLayout {
                visible: root.replacing && (root.page === "edit" || root.page === "confirm")
                Layout.fillWidth: true
                spacing: 5
                Copy {
                    text: !root.original ? "" : qsTr("%1  ·  %2¢  ·  Остаток %3 шт.")
                          .arg(root.buying ? qsTr("Покупка") : qsTr("Продажа"))
                          .arg(root.amount(Number(root.original.price) * 100, 2))
                          .arg(root.amount(Number(root.original.size) - Number(root.original.matched), 8))
                    color: "#f6ca6e"
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Copy {
                    text: !root.original ? "" : qsTr("Исполнено %1 из %2 шт.")
                          .arg(root.amount(root.original.matched, 8)).arg(root.amount(root.original.size, 8))
                }
                Copy {
                    visible: root.page === "confirm"
                    text: root.original ? qsTr("ID  %1").arg(root.original.orderId) : ""
                    font.family: "Hack"
                    font.pixelSize: 12
                }
            }

            ColumnLayout {
                visible: root.page === "edit"
                Layout.fillWidth: true
                spacing: 10
                RowLayout {
                    visible: !root.replacing
                    Layout.fillWidth: true
                    spacing: 7
                    Repeater {
                        model: ["BUY","SELL"]
                        AbstractButton {
                            id: direction
                            required property string modelData
                            property bool selected: root.side === modelData
                            property color hue: modelData === "BUY" ? "#55deb2" : "#ff8a9b"
                            objectName: "side" + modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.preferredHeight: 36
                            onClicked: { root.side = modelData; root.trading.reset() }
                            contentItem: Text {
                                text: direction.modelData === "BUY" ? qsTr("Покупка") : qsTr("Продажа")
                                color: direction.selected ? direction.hue : "#b2a2b0"
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle {
                                radius: 7
                                color: direction.selected ? (direction.modelData === "BUY" ? "#173c39" : "#452634") : "#322a33"
                                border.color: direction.selected ? direction.hue : "#443743"
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    ColumnLayout {
                        Layout.preferredWidth: 1
                        Layout.fillWidth: true
                        Copy { text: root.replacing ? qsTr("Новая цена, ¢") : qsTr("Цена, ¢") }
                        Field {
                            id: price
                            objectName: "priceField"
                            placeholderText: qsTr("0,00")
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            validator: RegularExpressionValidator { regularExpression: /[0-9]{1,2}([.,][0-9]{0,2})?/ }
                        }
                    }
                    ColumnLayout {
                        Layout.preferredWidth: 1
                        Layout.fillWidth: true
                        Copy { text: root.replacing ? qsTr("Новый остаток, шт.") : qsTr("Количество, шт.") }
                        Field {
                            id: sizeInput
                            objectName: "sizeField"
                            placeholderText: "0"
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            validator: RegularExpressionValidator { regularExpression: /[0-9]{1,10}([.,][0-9]{0,2})?/ }
                        }
                    }
                }
                Copy {
                    text: qsTr("Шаг %1  ·  Минимум %2")
                          .arg(root.book.tickCents > 0 ? root.amount(root.book.tickCents, 2) + "¢" : "—")
                          .arg(root.minimum ? qsTr("%1 шт.").arg(root.amount(root.minimum, 2)) : qsTr("уточнит биржа"))
                }
                CheckBox {
                    id: postOnly
                    objectName: "postOnly"
                    checked: true
                    text: qsTr("Post-only  ·  только в стакан")
                    font.pixelSize: 13
                    palette.windowText: "#eee4ec"
                    palette.text: "#eee4ec"
                    palette.buttonText: "#eee4ec"
                    padding: 0
                }
            }

            ColumnLayout {
                visible: root.page === "confirm"
                Layout.fillWidth: true
                Copy {
                    text: (root.buying ? qsTr("Купить %1 шт. по %2¢") : qsTr("Продать %1 шт. по %2¢"))
                          .arg(sizeInput.text).arg(price.text)
                    color: root.accent
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }
                Copy {
                    text: qsTr("Кошелёк  %1").arg(root.trading.wallet)
                    font.family: "Hack"
                    font.pixelSize: 12
                }
            }
            RowLayout {
                visible: root.page === "edit" || root.page === "confirm"
                Layout.fillWidth: true
                Copy { text: qsTr("Сумма без комиссии") }
                Copy { text: root.total; color: "#f9f2f7"; font.pixelSize: 17; font.weight: Font.DemiBold; horizontalAlignment: Text.AlignRight }
            }
            Copy {
                visible: root.page === "edit" || root.page === "confirm"
                text: postOnly.checked
                    ? qsTr("До отмены (GTC). Биржа отклонит заявку, если она может исполниться сразу.")
                    : qsTr("До отмены (GTC). Возможно немедленное исполнение по лимитной цене или лучше.")
                color: postOnly.checked ? "#bbadb9" : "#f1be79"
            }
            Copy {
                visible: root.replacing && (root.page === "edit" || root.page === "confirm")
                text: !root.unchanged ? qsTr("Заявка изменилась или данные устарели. Закройте окно и проверьте остаток.")
                      : root.page === "confirm"
                      ? qsTr("Прежняя заявка будет снята. Новая потеряет место в очереди и может быть отклонена.")
                      : qsTr("Изменится только остаток. Исполненная часть сохранится.")
                color: root.unchanged ? "#f5c376" : "#ff9d98"
            }

            ColumnLayout {
                visible: root.page === "orders"
                Layout.fillWidth: true
                Copy {
                    visible: root.trading.ordersReady && !root.trading.orders.length
                    text: qsTr("У подписанта нет открытых заявок по выбранному исходу.")
                }
                Copy {
                    visible: !!root.trading.ordersError
                    text: qsTranslate("Backend", root.trading.ordersError)
                    color: "#ffba88"
                }
                Copy {
                    visible: root.reading && !root.trading.ordersReady
                    text: qsTr("Обновляем заявки…")
                }
                Repeater {
                    model: root.trading.orders
                    Rectangle {
                        id: orderRow
                        required property int index
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: money.y + money.height + 10
                        color: "#18151a"
                        radius: 7
                        Column {
                            anchors { left: parent.left; leftMargin: 10; right: actions.left; top: parent.top; topMargin: 9 }
                            spacing: 4
                            Text {
                                text: (orderRow.modelData.side === "BUY" ? qsTr("Покупка  %1¢") : qsTr("Продажа  %1¢"))
                                      .arg(root.amount(Number(orderRow.modelData.price) * 100, 2))
                                color: orderRow.modelData.side === "BUY" ? "#48dfb0" : "#ff8797"
                                font.pixelSize: 14
                            }
                            Text {
                                width: parent.width
                                color: "#bfb1bd"
                                font.pixelSize: 12
                                elide: Text.ElideRight
                                text: qsTr("Исполнено %1 из %2")
                                      .arg(root.amount(orderRow.modelData.matched, 8))
                                      .arg(root.amount(orderRow.modelData.size, 8))
                            }
                        }
                        OrderValue {
                            id: money
                            rowKey: "Compact" + orderRow.index
                            order: orderRow.modelData
                            anchors { left: parent.left; right: parent.right; margins: 10 }
                            y: 58
                        }
                        Row {
                            id: actions
                            anchors { right: parent.right; top: parent.top; topMargin: 12 }
                            ActionButton {
                                objectName: "amend"
                                text: qsTr("Изменить")
                                visible: !!orderRow.modelData.editable
                                enabled: !root.busy && root.current && root.trading.ordersReady && !root.trading.uncertain
                                onClicked: root.editOrder(orderRow.modelData, true)
                            }
                            ActionButton {
                                objectName: "withdraw"
                                text: qsTr("Снять")
                                enabled: !root.busy && root.trading.ordersReady
                                onClicked: root.withdraw(orderRow.modelData, true)
                            }
                        }
                    }
                }
                Primary { text: qsTr("Обновить заявки"); onClicked: root.showOrders() }
                ActionButton { text: qsTr("Настройки"); onClicked: root.showAccount(); enabled: !root.busy }
            }

            Copy {
                visible: root.page === "cancel"
                text: qsTr("%1 по %2¢. Снять неисполненный остаток %3 шт.?")
                      .arg(root.cancelItem.side === "BUY" ? qsTr("Покупка") : qsTr("Продажа"))
                      .arg(root.amount(Number(root.cancelItem.price) * 100, 2))
                      .arg(root.amount(Number(root.cancelItem.size) - Number(root.cancelItem.matched), 8))
            }
            Copy {
                visible: root.page === "cancel" || (root.page === "receipt" && !!root.trading.receipt)
                text: qsTr("ID  %1").arg(root.page === "cancel" ? root.cancelItem.orderId : root.trading.receipt)
                font.family: "Hack"
                font.pixelSize: 12
            }
            Copy {
                visible: !!root.trading.message && !root.busy && !(root.page === "orders" && root.trading.success)
                color: root.trading.success ? "#56dbb1" : "#ffab9d"
                text: qsTranslate("Backend", root.trading.message)
                objectName: "tradeMessage"
            }
            Copy {
                visible: (root.page === "edit" || root.page === "confirm") && !root.current
                color: "#ffbc79"
                text: qsTr("Нет актуального стакана. Отправка недоступна.")
            }
            Copy {
                visible: root.busy
                color: "#e2b2c7"
                text: ({setup:qsTr("Устанавливаем SDK…"),connect:qsTr("Подключаем кошелёк…"),replace:qsTr("Проверяем и заменяем заявку…"),
                       place:qsTr("Отправляем заявку…"),cancel:qsTr("Снимаем заявку…"),forget:qsTr("Удаляем ключ…")})[root.trading.task] || ""
            }
            Copy {
                visible: root.trading.uncertain
                color: "#ffc481"
                text: qsTr("Сверьте заявки и сделки на Polymarket, прежде чем отправлять новую заявку.")
            }
            ActionButton {
                visible: root.trading.uncertain
                text: qsTr("Я сверил(а) результат на бирже")
                enabled: !root.busy
                onClicked: root.trading.acknowledge()
            }
            Primary {
                visible: root.page === "edit"
                objectName: "reviewButton"
                text: root.replacing ? qsTr("Проверить изменения") : root.connected ? qsTr("Проверить заявку") : qsTr("Подключить кошелёк")
                enabled: root.current && !root.busy && !root.trading.uncertain && root.unchanged
                onClicked: root.review()
            }
            RowLayout {
                Layout.fillWidth: true
                visible: ["cancel","confirm","forget"].includes(root.page)
                ActionButton {
                    text: qsTr("Назад")
                    enabled: !root.busy
                    onClicked: {
                        root.trading.reset()
                        if (root.page === "cancel" && !root.fromList) {
                            root.close()
                            return
                        }
                        root.page = root.page === "confirm" ? "edit" : root.page === "forget" ? "settings" : "orders"
                    }
                }
                Primary {
                    objectName: "confirmButton"
                    text: root.page === "confirm" ? (root.replacing ? qsTr("Снять и заменить") : root.buying ? qsTr("Подтвердить покупку") : qsTr("Подтвердить продажу"))
                        : root.page === "cancel" ? qsTr("Снять остаток") : qsTr("Удалить ключ")
                    enabled: !root.busy && !root.reading
                        && (root.page !== "cancel" || (root.connected && root.trading.ordersReady))
                        && (root.page !== "confirm" || (root.current && root.connected && !root.trading.uncertain && root.unchanged))
                    onClicked: {
                        if (root.page === "forget") root.trading.forget()
                        else if (root.page === "cancel") root.trading.cancelOrder(root.asset, root.cancelItem.orderId)
                        else root.trading.submit()
                    }
                }
            }
            Primary {
                visible: root.page === "receipt" && root.connected && root.hasMarket
                text: qsTr("Открытые заявки")
                onClicked: root.showOrders()
            }
            ActionButton {
                visible: root.page === "receipt"
                Layout.alignment: Qt.AlignHCenter
                text: qsTr("Готово")
                onClicked: root.close()
            }
        }
    }
}

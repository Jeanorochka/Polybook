#include "applanguage.h"
#include "orderbook.h"
#include "session.h"
#include "trading.h"
#include "testnetwork.h"

#include <QClipboard>
#include <QColor>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>
#include <QTemporaryDir>
#include <QSettings>
#include <QFile>
#include <QDir>

namespace {
const QByteArray eventData = R"({
    "title":"Bitcoin price at the end of the month",
    "markets":[
        {"slug":"higher","question":"Will the Bitcoin price be above $100,000?",
        "outcomes":["Yes","No"],"clobTokenIds":["11","12"]},
        {"slug":"lower","question":"Will Bitcoin close below $90,000?",
        "outcomes":["Yes","No"],"clobTokenIds":["21","22"]}
    ]
})";

const QByteArray marketData = R"({
    "slug":"price","question":"Bitcoin Up or Down — December 26",
    "outcomes":["Up","Down"],"clobTokenIds":["31","32"]
})";

QString snapshot(const QString &token)
{
    QJsonArray sell, buy;
    for (int i = 0; i < 29; ++i) {
        sell.append(QJsonObject{{"price", (524 + i) / 1000.0}, {"size", 80.75 + (i*313) % 789}});
        buy.append(QJsonObject{{"price", (522 - i) / 1000.0}, {"size", 200.56 + (i*107) % 456}});
    }
    const QJsonObject book{{"event_type", "book"}, {"asset_id", token}, {"bids", buy}, {"min_order_size", "5"},
                           {"asks", sell}, {"last_trade_price", "0.523"}, {"tick_size", "0.001"}};
    return QString::fromUtf8(QJsonDocument(QJsonArray{book}).toJson(QJsonDocument::Compact));
}

QQuickItem *itemByName(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name)
        return root;
    for (auto *child : root->childItems()) {
        if (auto *match = itemByName(child, name))
            return match;
    }
    return nullptr;
}

void capture(QQuickWindow *window, const QString &name)
{
    const auto dir = qEnvironmentVariable("POLYBOOK_TEST_IMAGES");
    if (dir.isEmpty())
        return;
    QTest::qWait(100);
    QVERIFY(window->grabWindow().save(dir + '/' + name + ".png"));
}
} // namespace

class OrderBookTest : public QObject
{
    Q_OBJECT
private slots:
    void streamingLevels()
    {
        OrderBook book;
        book.m_tokenId = "11";
        book.handleMessage(R"([{"event_type":"book","asset_id":"11",
            "bids":[{"price":"0.4","size":"50"},{"price":"0.42","size":"100"}],
            "asks":[{"price":"0.460","size":"25"},{"price":"0.44","size":"75"}]}])");
        QCOMPARE(book.bestBid(), 0.42);
        QCOMPARE(book.bestAsk(), 0.44);
        QCOMPARE(book.spread(), 0.02);
        QCOMPARE(book.bids().last().toMap()["total"].toDouble(), 150.0);
        QCOMPARE(book.bids().last().toMap()["cost"].toDouble(), 62.0);
        QCOMPARE(book.asks().last().toMap()["cost"].toDouble(), 44.5);
        book.handleMessage(R"({"event_type":"price_change","price_changes":[
            {"asset_id":"11","price":"0.4200","size":"45","side":"BUY"},
            {"asset_id":"22","price":"0.43","size":"9","side":"BUY"},
            {"asset_id":"11","price":"0.440","size":"0","side":"SELL"}]})");
        book.handleMessage(R"({"event_type":"last_trade_price","asset_id":"11","price":"0.43"})");
        book.handleMessage(R"({"event_type":"tick_size_change","asset_id":"11","new_tick_size":"0.001"})");
        book.publish();
        QCOMPARE(book.lastPrice(), 0.43);
        QCOMPARE(book.priceDecimals(), 1);
        QCOMPARE(book.bids().size(), 2);
        QCOMPARE(book.bids().first().toMap()["size"].toDouble(), 45.0);
        QCOMPARE(book.asks().size(), 1);
        QCOMPARE(book.spread(), 0.04);
        book.handleMessage(R"({"event_type":"market_resolved","assets_ids":["11","22"]})");
        QCOMPARE(book.state(), "error");
        QVERIFY(!book.hasSnapshot());
        QVERIFY(book.bids().isEmpty() && book.asks().isEmpty());
    }

    void sequenceRecovery()
    {
        OrderBook book;
        book.m_tokenId = "11";
        const auto first = QStringLiteral(R"({"event_type":"book","asset_id":"11","epoch":"a","seq":0,
            "bids":[{"price":"0.2","size":"10"}],"asks":[]})");
        const auto changes = QStringLiteral(R"({"event_type":"price_change","price_changes":[
            {"asset_id":"11","side":"BUY","price":"0.21","size":"2","epoch":"a","seq":1},
            {"asset_id":"11","side":"BUY","price":"0.21","size":"0","epoch":"a","seq":1}]})");
        book.handleMessage(first);
        book.handleMessage(changes);
        book.handleMessage(first);  // Older snapshot and duplicate delta are ignored.
        book.publish();
        QCOMPARE(book.bestBid(), 0.21);
        QCOMPARE(book.spread(), -1.0);
        book.handleMessage(R"({"event_type":"price_change","price_changes":[
            {"asset_id":"11","side":"BUY","price":"0.23","size":"2","epoch":"a","seq":2},
            {"asset_id":"11","side":"BUY","price":"0.24","size":"2","epoch":"a","seq":4}]})");
        book.publish();
        QVERIFY(book.stale());
        QCOMPARE(book.bestBid(), 0.21);
        book.handleMessage(changes);
        book.publish();
        QVERIFY(book.stale());
        book.handleMessage(first);
        QVERIFY(!book.stale());
        QCOMPARE(book.bestBid(), 0.2);
        book.handleMessage(R"({"event_type":"price_change","price_changes":[
            {"asset_id":"11","side":"BUY","price":"0.25","size":"2","epoch":"b","seq":1}]})");
        QVERIFY(book.stale());
        book.handleMessage(snapshot("11"));
        book.handleMessage(R"({"event_type":"book","asset_id":"11","bids":[{"size":"5"}],"asks":[]})");
        QVERIFY(book.stale());
        QCOMPARE(book.bestBid(), 0.522);
    }

    void restFallback()
    {
        TestNetwork net;
        OrderBook book(nullptr, &net);
        book.m_tokenId = "11";
        book.requestSnapshot();
        QVERIFY(net.last);
        QCOMPARE(net.last->url(), QUrl("https://clob.polymarket.com/book?token_id=11"));
        net.last->finish(200, R"({"asset_id":"11","bids":[{"price":"0.12","size":"40"}],"asks":[]})");
        QCOMPARE(book.state(), "polling");
        QCOMPARE(book.bestBid(), 0.12);
        QVERIFY(!book.stale());

        book.requestSnapshot();
        net.last->finish(429);
        QVERIFY(book.stale());
        QCOMPARE(book.bestBid(), 0.12);
        QCOMPARE(book.m_poll.interval(), 15000);
        book.requestSnapshot();
        auto *late = net.last;
        book.handleMessage(snapshot("11"));
        QVERIFY(late->cancelled);
        late->finish(200, R"({"asset_id":"11","bids":[],"asks":[]})");
        QCOMPARE(book.state(), "live");
        QCOMPARE(book.bestBid(), 0.522);
        QCOMPARE(book.lastPrice(), 0.523);
        QVERIFY(!book.stale());

        book.clear();
        book.m_tokenId = "12";
        book.requestSnapshot();
        auto *old = net.last;
        book.clear();
        book.m_tokenId = "21";
        book.requestSnapshot();
        old->finish(200, R"({"asset_id":"12","bids":[],"asks":[]})");
        QVERIFY(!book.hasSnapshot());
        // A late REST response can fill a missing trade, but never revert WS levels.
        book.handleMessage(R"({"event_type":"book","asset_id":"21","bids":[{"price":"0.3","size":"1"}],"asks":[]})");
        net.last->finish(200, R"({"asset_id":"21","bids":[],"asks":[],"last_trade_price":"0.32"})");
        book.publish();
        QCOMPARE(book.bestBid(), 0.3);
        QCOMPARE(book.lastPrice(), 0.32);
        QCOMPARE(book.state(), "live");
    }

    void tradingUi()
    {
        TestNetwork net;
        MarketResolver resolver(net);
        Session session(resolver);
        OrderBook book;
        Trading trading(session, book);
        QVERIFY(trading.firstRun());
        QVERIFY(!trading.installed());
        // Local process only, no SDK, no real keys, no system keyring and no sockets.
        trading.m_program = QStringLiteral(R"PY(
import sys,json
placed=False
for line in sys.stdin:
    r=json.loads(line)
    response=dict(id=r["id"],ok=True,message="Готово",unknown=False)
    if r["op"]=="connect":
        assert r["key"] in ("0"*64,"")
        response.update(wallet=r["wallet"],saved=True,balance="0.00")
    elif r["op"]=="place":
        assert not placed and r["asset"]=="21" and r["price"]=="0.5240"
        assert r["size"]=="10" and r["side"]=="SELL" and r["postOnly"]
        placed=True
        response.update(orderId="test-id",message="Заявка выставлена.",status="live")
    elif r["op"]=="list":
        orders=[]
        if placed and r["asset"]=="21":
            orders.append(dict(orderId="test-id",price="0.524",side="SELL",size="10",matched="1",editable=True))
        response.update(orders=orders)
    elif r["op"]=="cancel":
        assert placed and r["orderId"]=="test-id" and r["asset"]=="21"
        placed=False
        response.update(orderId="test-id",message="Заявка отменена.")
    elif r["op"]!="forget":
        raise RuntimeError()
    print(json.dumps(response),flush=True)
)PY");
        connect(&session, &Session::watch, &book, [&book](const QString &token, const QString &) {
            book.clear();
            book.m_tokenId = token;
            emit book.tokenIdChanged();
            book.handleMessage(snapshot(token));
        });
        AppLanguage language;
        QVERIFY(!language.chosen());
        QQmlApplicationEngine engine;
        connect(&language, &AppLanguage::changed, &engine, &QQmlEngine::retranslate);
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.setInitialProperties({{"languagePrefs",QVariant::fromValue(&language)},
                                     {"session", QVariant::fromValue(&session)},
                                     {"trading", QVariant::fromValue(&trading)},
                                     {"book", QVariant::fromValue(&book)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->showNormal();
        window->resize(520,748);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto get = [window](const QString &name) { return itemByName(window->contentItem(), name); };
        auto click = [&](const QString &name) {
            QTest::qWait(55);
            auto *item = get(name);
            QVERIFY2(item && item->isVisible() && item->isEnabled(),qPrintable(name));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        QTRY_VERIFY(get("firstLanguageEn") && get("firstLanguageEn")->isVisible());
        capture(window, "language");
        click("firstLanguageZh");
        QTRY_COMPARE(language.code(), "zh-CN");
        QTRY_VERIFY(get("skipLogin") && get("skipLogin")->isVisible());
        QCOMPARE(get("skipLogin")->property("text").toString(), "仅查看行情");
        capture(window,"welcomeZh");
        click("settingsLanguageEn");
        QTRY_COMPARE(language.code(), "en");
        QTRY_VERIFY(get("installSdk") && get("installSdk")->isVisible());
        QCOMPARE(get("skipLogin")->property("text").toString(), "View only");
        capture(window,"welcomeEn");
        QCOMPARE(QSettings().value("uiLanguage").toString(),"en");
        click("settingsLanguageRu");
        QTRY_COMPARE(get("skipLogin")->property("text").toString(), "Только просмотр");
        QTRY_VERIFY(get("installSdk") && get("installSdk")->isVisible());
        capture(window, "welcome");
        const QString dir = QFileInfo(trading.m_python).absolutePath();
        QVERIFY(QDir().mkpath(dir));
        QVERIFY(QFile::link("/usr/bin/python3", trading.m_python));
        QFile marker(dir + "/../.polybook-ready");
        QVERIFY(marker.open(QIODevice::WriteOnly));
        marker.close();
        emit trading.changed();
        QVERIFY(trading.installed());
        auto *input = get("signingKey");
        QVERIFY(input);
        QCOMPARE(input->property("echoMode").toInt(), 2);
        const QString address = "0x" + QString(40, '1');
        get("walletAddress")->setProperty("text", address);
        input->forceActiveFocus();
        QGuiApplication::clipboard()->setText(QString(64, '0'));
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(input->property("text").toString().size(), 64);
        QVERIFY(get("marketUrl")->property("text").toString().isEmpty());
        capture(window, "credentials");
        click("loginButton");
        QTRY_COMPARE_WITH_TIMEOUT(trading.wallet(), address, 2500);
        QVERIFY(input->property("text").toString().isEmpty());
        QCOMPARE(trading.savedWallet(), address);
        QCOMPARE(trading.balance(), "0.00");
        QCOMPARE(get("balanceLabel")->property("funds").toString(),"0,00");
        click("settingsLanguageEn");
        QTRY_COMPARE(get("balanceLabel")->property("funds").toString(),"0.00");
        QCOMPARE(trading.savedWallet(), address);
        QCOMPARE(trading.wallet(), address);
        QVERIFY(QSettings().value("resume").toBool());
        click("settingsLanguageRu");
        QTRY_COMPARE(get("balanceLabel")->property("funds").toString(),"0,00");
        QSettings settings;
        settings.sync();
        QFile config(settings.fileName());
        QVERIFY(config.open(QIODevice::ReadOnly));
        QVERIFY(!config.readAll().contains(QByteArray(64,'0')));
        click("closePanel");
        QTest::qWait(60);
        get("marketUrl")->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QVERIFY(get("marketUrl")->property("text").toString().isEmpty());
        QVERIFY(!session.loading());
        session.open("https://polymarket.com/event/test/lower");
        net.last->finish(200,eventData);
        QTRY_VERIFY(get("bid0"));
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.task().isEmpty(), 2500);
        QVERIFY(trading.orders().isEmpty());
        QVERIFY(!trading.prepare("22","SELL","52,4","10",true));
        QVERIFY(!trading.prepare("21","SELL","52,41","10",true));
        QVERIFY(!trading.prepare("21","SELL","52,2","10",true));
        QVERIFY(!trading.prepare("21","BUY","52,2","0",true));
        QVERIFY(trading.prepare("21","SELL","52,4","10",true));
        session.selectOutcome(1);
        QVERIFY(trading.m_draft.isEmpty());
        trading.submit();
        QVERIFY(trading.task().isEmpty() || trading.task() == "list");
        session.selectOutcome(0);
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.task().isEmpty(), 2500);
        click("ask0");
        QTRY_VERIFY(get("priceField") && get("priceField")->isVisible());
        QCOMPARE(get("priceField")->property("text").toString(), "52,4");
        get("sizeField")->setProperty("text","10");
        capture(window,"ticket");
        click("reviewButton");
        QTRY_VERIFY(get("confirmButton")->isVisible());
        QVERIFY(trading.task().isEmpty());
        capture(window,"confirm");
        click("confirmButton");
        QTRY_COMPARE_WITH_TIMEOUT(trading.receipt(), "test-id", 2500);
        QTRY_COMPARE_WITH_TIMEOUT(trading.orders().size(),1,2500);
        QCOMPARE(trading.receipt(), "test-id"); // Background reads must not replace the receipt.
        QVERIFY(trading.success());
        capture(window,"receipt");
        click("closePanel");
        click("settingsButton");
        click("openOrders");
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.task().isEmpty(), 2500);
        capture(window, "orders");
        click("withdraw");
        capture(window, "cancel");
        click("confirmButton");
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.orders().isEmpty() && trading.task().isEmpty(), 2500);
        QCOMPARE(trading.message(), "Заявка отменена.");
        QVERIFY(!QSettings().value("pendingCheck").toBool());
        QVERIFY(trading.orders().isEmpty());
        QCOMPARE(warnings.count(),0);
        Trading restored(session,book);
        restored.m_program=trading.m_program;
        QVERIFY(!restored.firstRun());
        restored.startup();
        QTRY_COMPARE_WITH_TIMEOUT(restored.wallet(),address,2500);
        QTRY_VERIFY_WITH_TIMEOUT(restored.ordersReady() && restored.task().isEmpty(), 2500);
        QCOMPARE(restored.savedWallet(), address);
        restored.forget();
        QTRY_VERIFY_WITH_TIMEOUT(restored.savedWallet().isEmpty(),2500);
        QVERIFY(restored.wallet().isEmpty());
        QVERIFY(restored.balance().isEmpty());
    }

    void desktopOrders()
    {
        TestNetwork net;
        MarketResolver resolver(net);
        Session session(resolver);
        OrderBook book;
        Trading trading(session, book);
        trading.m_firstRun = false;
        trading.m_wallet = "0x" + QString(40, '1');
        trading.m_python = "/usr/bin/python3";
        trading.m_program = QStringLiteral(R"PY(
import json,sys
def row(i, price, side, size, matched):
    return dict(orderId=i, price=price, side=side, size=size, matched=matched, editable=True)
orders=[row("first","0.524","SELL","10","1"), row("second","0.520","BUY","25","3.50"),
        row("third","0.52","BUY","10","0"), row("fourth","0.530","SELL","80","20")]
for line in sys.stdin:
    r=json.loads(line)
    response=dict(id=r["id"],ok=True,message="Готово",unknown=False)
    if r["op"]=="list":
        response.update(orders=orders if r["asset"]=="21" else [],balance="1234.56")
    elif r["op"]=="replace":
        assert r["asset"]=="21" and orders[0]["orderId"]==r["orderId"]=="first"
        assert (r["oldPrice"],r["oldSize"],r["oldMatched"]) == ("0.524","10","1")
        assert r["price"]=="0.5280" and r["size"]=="12" and r["side"]=="SELL" and r["postOnly"]
        orders[0]=row("new","0.528","SELL","12","0")
        response.update(orderId="new",oldOrderId="first",message="Заявка заменена.",status="live")
    elif r["op"]=="cancel":
        assert r["asset"]=="21" and orders[0]["orderId"]==r["orderId"]=="new"
        orders.pop(0)
        response.update(orderId="new",message="Заявка отменена.")
    else:
        raise RuntimeError("Unexpected action")
    print(json.dumps(response),flush=True)
)PY");
        connect(&session, &Session::watch, &book, [&book](const QString &token, const QString &) {
            book.clear();
            book.m_tokenId = token;
            emit book.tokenIdChanged();
            book.handleMessage(snapshot(token));
        });
        AppLanguage language;
        language.select("ru");
        QQmlApplicationEngine engine;
        connect(&language, &AppLanguage::changed, &engine, &QQmlEngine::retranslate);
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.setInitialProperties({{"languagePrefs",QVariant::fromValue(&language)},
                                     {"session", QVariant::fromValue(&session)},
                                     {"trading", QVariant::fromValue(&trading)},
                                     {"book", QVariant::fromValue(&book)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_COMPARE(window->visibility(), QWindow::Maximized);
        window->showNormal();
        window->resize(1280,820);
        auto get = [window](const QString &name) { return itemByName(window->contentItem(), name); };
        auto click = [&](const QString &name) {
            QTest::qWait(55);
            auto *item = get(name);
            QVERIFY2(item && item->isVisible() && item->isEnabled(),qPrintable(name));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        auto own = [&](const QString &name) {
            auto *item = get(name);
            return item && item->property("ownSize").isValid() ? item->property("ownSize").toDouble() : -1.;
        };
        QGuiApplication::clipboard()->setText("https://polymarket.com/event/test/lower");
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QTRY_VERIFY(session.loading() && net.last);
        net.last->finish(200,eventData);
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.orders().size() == 4,2500);
        QTRY_VERIFY(get("ordersPanel") && get("ordersPanel")->isVisible() && get("editOrder0"));
        QVERIFY(get("depthList"));
        auto *ladder = get("depthList");
        QVERIFY(get("ordersPanel")->mapToScene(QPointF()).x() >=
                ladder->mapToScene(QPointF(ladder->width(), 0)).x());
        QTRY_COMPARE(own("ask0"), 9.);
        QCOMPARE(own("bid0"), 0.);
        QCOMPARE(own("bid2"), 31.5); // Different price strings, same tick, two open remainders.
        QCOMPARE(own("ask2"), 0.);
        QCOMPARE(own("ask6"), 60.);
        QTRY_COMPARE(get("balanceLabel")->property("funds").toString(),QString::fromUtf8("1 234,56"));
        auto checkOutcomeColors = [&](bool yes) {
            auto *yesButton = get("outcome0");
            auto *noButton = get("outcome1");
            auto *label = get("ordersOutcome");
            QVERIFY(yesButton && noButton && label);
            auto *yesText = yesButton->property("contentItem").value<QQuickItem *>();
            auto *noText = noButton->property("contentItem").value<QQuickItem *>();
            auto *selected = (yes ? yesButton : noButton)->property("background").value<QQuickItem *>();
            QVERIFY(yesText && noText && selected);
            QCOMPARE(yesText->property("color").value<QColor>(), QColor("#53dfb7"));
            QCOMPARE(noText->property("color").value<QColor>(), QColor("#ff8899"));
            QCOMPARE(selected->property("color").value<QColor>(), QColor(yes ? "#184f43" : "#61313e"));
            QCOMPARE(label->property("color").value<QColor>(), QColor(yes ? "#53dfb7" : "#ff8899"));
        };
        checkOutcomeColors(true);
        auto visibleValue = [&](const QString &name) {
            auto *item = get(name);
            return item && item->isVisible() ? item->property("text").toString() : QString{};
        };
        auto checkOrderValues = [&](bool comma) {
            QTRY_COMPARE(visibleValue("orderValue0"), comma ? "5,24 pUSD" : "5.24 pUSD");
            QCOMPARE(visibleValue("openValue0"), comma ? "4,716 pUSD" : "4.716 pUSD");
            QCOMPARE(visibleValue("orderValue1"), comma ? "13,00 pUSD" : "13.00 pUSD");
            QCOMPARE(visibleValue("openValue1"), comma ? "11,18 pUSD" : "11.18 pUSD");
            QTRY_COMPARE(visibleValue("orderValue2"), comma ? "5,20 pUSD" : "5.20 pUSD");
            QVERIFY(!get("openValue2") || !get("openValue2")->isVisible());
        };
        checkOrderValues(true);
        capture(window,"desktop");
        click("settingsButton");
        click("settingsLanguageEn");
        QTRY_COMPARE(get("orderButton")->property("text").toString(),"Order");
        QCOMPARE(get("balanceLabel")->property("funds").toString(),QString::fromUtf8("1 234.56"));
        QVERIFY(!trading.wallet().isEmpty());
        QCOMPARE(own("ask0"),9.);
        click("closePanel");
        checkOrderValues(false);
        capture(window,"desktopEn");
        click("settingsButton");
        click("settingsLanguageZh");
        QTRY_COMPARE(get("orderButton")->property("text").toString(), "下单");
        QCOMPARE(get("balanceLabel")->property("funds").toString(),QString::fromUtf8("1 234.56"));
        QVERIFY(!trading.wallet().isEmpty());
        QCOMPARE(own("ask0"),9.);
        click("closePanel");
        checkOrderValues(false);
        capture(window,"desktopZh");
        click("settingsButton");
        click("settingsLanguageRu");
        click("closePanel");
        click("editOrder0");
        QTRY_VERIFY(get("priceField") && get("priceField")->isVisible());
        QCOMPARE(get("priceField")->property("text").toString(), "52,4");
        QCOMPARE(get("sizeField")->property("text").toString(), "9");
        QVERIFY(!get("sideBUY") || !get("sideBUY")->isVisible() || !get("sideBUY")->isEnabled());
        QVERIFY(get("postOnly")->property("checked").toBool());
        get("priceField")->setProperty("text","52,8");
        get("sizeField")->setProperty("text","12");
        capture(window,"amend");
        click("reviewButton");
        QTRY_VERIFY(get("confirmButton") && get("confirmButton")->isVisible());
        QCOMPARE(own("ask0"), 9.);
        QVERIFY(trading.receipt().isEmpty());
        capture(window,"amendConfirm");
        click("confirmButton");
        QTRY_COMPARE_WITH_TIMEOUT(trading.receipt(),"new",2500);
        QTRY_COMPARE_WITH_TIMEOUT(own("ask4"), 12.,2500);
        QCOMPARE(own("ask0"), 0.);
        QCOMPARE(own("bid2"), 31.5);
        QCOMPARE(trading.message(), "Заявка заменена.");
        QVERIFY(!trading.uncertain());
        click("closePanel");
        QTRY_COMPARE(visibleValue("orderValue0"), "6,336 pUSD");
        QVERIFY(!get("openValue0") || !get("openValue0")->isVisible());
        click("cancelOrder0");
        QTRY_VERIFY(get("confirmButton") && get("confirmButton")->isVisible());
        click("confirmButton");
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.orders().size()==3,2500);
        QCOMPARE(own("ask4"), 0.);
        QCOMPARE(own("ask6"), 60.);
        click("closePanel");
        click("outcome1");
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.orders().isEmpty(),2500);
        QTRY_COMPARE(own("bid2"), 0.);
        QCOMPARE(own("ask6"), 0.);
        checkOutcomeColors(false);
        capture(window,"desktopNo");
        window->resize(520,748);
        QTRY_VERIFY(!get("ordersPanel") || !get("ordersPanel")->isVisible());
        QCOMPARE(warnings.count(),0);
    }

    void orderRefreshAndFillRace()
    {
        TestNetwork net;
        MarketResolver resolver(net);
        Session session(resolver);
        OrderBook book;
        bool leakedOldOrder = false;
        Trading trading(session, book);
        trading.m_wallet = "0x" + QString(40, '1');
        trading.m_python = "/usr/bin/python3";
        trading.m_program = QStringLiteral(R"PY(
import json,sys,time
count=0
for line in sys.stdin:
    r=json.loads(line)
    assert r["op"]=="list"  # A fill after review must stop submission before the worker.
    if r["asset"]=="21":
        time.sleep(0.1)
    else:
        count+=1
    order=dict(orderId="old" if r["asset"]=="21" else "current", price="0.524",
               side="SELL",size="10",matched="1" if count<2 else "3",editable=True)
    response=dict(id=r["id"],ok=True,message="",unknown=False,orders=[order])
    if count==3:
        response.update(ok=False,message="Нет связи")
    print(json.dumps(response),flush=True)
)PY");
        connect(&session, &Session::watch, &book, [&book](const QString &token, const QString &) {
            book.clear();
            book.m_tokenId = token;
            emit book.tokenIdChanged();
            book.handleMessage(snapshot(token));
        });
        session.open("https://polymarket.com/event/test/lower");
        net.last->finish(200,eventData);
        trading.refresh();
        QCOMPARE(trading.task(), "list");
        connect(&trading, &Trading::ordersChanged, this, [&] {
            for (const auto &row : trading.orders())
                if (row.toMap().value("orderId") == "old") leakedOldOrder = true;
        });
        session.selectOutcome(1);
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.task().isEmpty(), 2500);
        QVERIFY(!leakedOldOrder);
        QCOMPARE(trading.orders().size(), 1);
        const auto original = trading.orders().first().toMap();
        QCOMPARE(original.value("orderId").toString(), "current");
        QVERIFY(!trading.prepareChange("22",original,"52,4","9",true)); // Unchanged.
        QVERIFY(!trading.prepareChange("22",original,"52,2","9",true)); // Would cross.
        QVERIFY(!trading.prepareChange("21",original,"52,8","9",true)); // Wrong token.
        QVERIFY(trading.prepareChange("22",original,"52,8","9",true));
        trading.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.task().isEmpty(), 2500);
        QCOMPARE(trading.orders().first().toMap().value("matched").toString(), "3");
        trading.submit();
        QVERIFY(trading.task().isEmpty());
        QVERIFY(!trading.uncertain());
        QVERIFY(!trading.prepareChange("22",original,"52,8","9",true));
        trading.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!trading.ordersReady() && !trading.ordersError().isEmpty(), 2500);
        trading.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersReady() && trading.ordersError().isEmpty(), 2500);
        const auto lastRead = trading.ordersUpdatedAt();
        QVERIFY(lastRead.isValid());
        QTRY_VERIFY_WITH_TIMEOUT(trading.ordersUpdatedAt() > lastRead, 5000); // periodic poll
    }

    void uncertainAfterRestart()
    {
        TestNetwork net;
        MarketResolver resolver(net);
        Session session(resolver);
        OrderBook book;
        Trading original(session,book);
        original.m_program = QStringLiteral("import sys; sys.stdin.readline()");
        original.m_python = QStringLiteral("/usr/bin/python3");
        original.send("place", {});
        QVERIFY(QSettings().value("pendingCheck").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(original.uncertain(), 2500);
        Trading restarted(session,book);
        QVERIFY(restarted.uncertain());
        restarted.acknowledge();
        Trading checked(session,book);
        QVERIFY(!checked.uncertain());
    }

    void bundledIcon()
    {
        const QIcon icon(":/ui/icon.png");
        for (const int size : {16, 32, 64, 128}) {
            const auto pixmap = icon.pixmap(size, size);
            QVERIFY(!pixmap.isNull());
            QCOMPARE(pixmap.size(), QSize(size, size));
        }
    }

    void languagePersistence()
    {
        {
            AppLanguage language;
            language.select("en");
            QCOMPARE(QCoreApplication::translate("Backend", "Polymarket не вернул данные рынка (HTTP 429)."),
                     "Polymarket returned no market data (HTTP 429).");
            QCOMPARE(QCoreApplication::translate("Trading","Не удалось подключиться к Polymarket. Проверьте соединение."),
                     "Не удалось подключиться к Polymarket. Проверьте соединение.");
        }
        AppLanguage restored;
        QCOMPARE(restored.code(), "en");
        restored.select("invalid");
        QCOMPARE(restored.code(), "en");
        restored.select("ru");
        QCOMPARE(restored.code(), "ru");
        restored.select("zh-CN");
        QCOMPARE(QCoreApplication::translate("Backend", "Polymarket не вернул данные рынка (HTTP 429)."),
                 "Polymarket 未返回市场数据（HTTP 429）。");
        QCOMPARE(QSettings().value("uiLanguage").toString(),"zh-CN");
        restored.select("ru");
    }

    void tradeTapeUi()
    {
        TestNetwork net;
        MarketResolver resolver(net);
        Session session(resolver);
        OrderBook book(nullptr, &net);
        Trading trading(session, book);
        trading.m_firstRun = false;
        connect(&session, &Session::watch, &book, [&book](const QString &token) {
            book.clear();
            book.m_tokenId = token;
            emit book.tokenIdChanged();
            book.handleMessage(snapshot(token));
        });
        AppLanguage language;
        language.select("ru");
        QQmlApplicationEngine engine;
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.setInitialProperties({{"languagePrefs", QVariant::fromValue(&language)},
                                     {"session", QVariant::fromValue(&session)},
                                     {"trading", QVariant::fromValue(&trading)},
                                     {"book", QVariant::fromValue(&book)},
                                     {"initialLink", "https://polymarket.com/event/bitcoin-above-100k-on-january-31"}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->showNormal();
        window->resize(1440, 842);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(net.last);
        net.last->finish(200, R"({"markets":[{"question":"Will Bitcoin be above $100,000 on January 31?",
            "outcomes":["Yes","No"],"clobTokenIds":["11","12"]}]})");
        QCOMPARE(book.tokenId(), "11");

        auto get = [window](const QString &name) { return itemByName(window->contentItem(), name); };
        auto click = [&](const QString &name) {
            auto *item = get(name);
            QVERIFY2(item && item->isVisible() && item->isEnabled(), qPrintable(name));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        auto *depth = get("orderBook");
        auto *orders = get("ordersPanel");
        auto *tape = get("tradeTape");
        auto *list = get("tapeList");
        QVERIFY(depth && orders && tape && list);
        auto threeColumns = [&] {
            return orders->isVisible() && tape->isVisible() && tape->width() >= 238
                && depth->x() + depth->width() < tape->x()
                && tape->x() + tape->width() < orders->x()
                && tape->height() == depth->height() && tape->height() == orders->height();
        };
        QTRY_VERIFY(threeColumns());
        QCOMPARE(list->property("count").toInt(), 0); // A snapshot price is not a trade.

        // Only populate the view after selection, without starting an order worker.
        trading.m_wallet = "demo";
        trading.m_ordersUpdatedAt = QDateTime::currentDateTime();
        trading.m_orders = {
            QVariantMap{{"orderId","bid"}, {"side","BUY"}, {"price","0.520"}, {"size","250"}, {"matched","65"}},
            QVariantMap{{"orderId","ask"}, {"side","SELL"}, {"price","0.528"}, {"size","150"}, {"matched","0"}}};
        trading.setBalance("1248.50");
        emit trading.changed();
        emit trading.ordersChanged();
        emit trading.ordersStatusChanged();
        QTRY_VERIFY(get("editOrder0") && get("editOrder1"));

        const auto now = QDateTime::currentMSecsSinceEpoch();
        auto print = [&](const QString &token, int seconds, bool buy, double size) {
            const QJsonObject event{{"event_type", "last_trade_price"}, {"asset_id", token},
                {"side", buy ? "BUY" : "SELL"}, {"price", buy ? "0.524" : "0.522"},
                {"size", QString::number(size)}, {"timestamp", QString::number(now + seconds * 1000)}};
            book.handleMessage(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));
        };
        for (int i = 27; i >= 0; --i)
            print("11", -i, i % 5 < 2 || i % 7 == 3, 25 + (i * 73 % 481) + (i % 3) * .25);
        QTRY_COMPARE(list->property("count").toInt(), 28);
        QTRY_COMPARE(book.lastPrice(), 0.524);
        capture(window, "tradeTape");

        click("tapePause");
        QSignalSpy updates(&book, &OrderBook::tapeChanged);
        print("11", 1, false, 17.5);
        QTRY_VERIFY(!updates.isEmpty());
        QCOMPARE(book.tape().size(), 29);
        QTRY_COMPARE(book.lastPrice(), 0.522);
        QCOMPARE(list->property("count").toInt(), 28);
        click("tapePause");
        QTRY_COMPARE(list->property("count").toInt(), 29);
        click("tapeToggle");
        QTRY_COMPARE(tape->width(), 32.);
        window->resize(1180, 780);
        QTRY_VERIFY(orders->mapToScene(QPointF(orders->width(), 0)).x() <= 1180);
        click("tapeToggle");
        QTRY_VERIFY(threeColumns());
        QTRY_COMPARE(list->property("count").toInt(), 29);
        capture(window, "tradeTape1180");

        window->resize(900, 700);
        QTRY_VERIFY(orders->y() + orders->height() < tape->y() && orders->x() == tape->x());
        capture(window, "tradeTapeStacked");
        click("tapeToggle");
        QTRY_COMPARE(tape->height(), 34.);
        click("tapeToggle");
        QTRY_VERIFY(tape->height() > 100);
        window->resize(640, 620);
        QTRY_VERIFY(!orders->isVisible() && depth->width() >= 320 && tape->width() >= 235
                    && depth->x() + depth->width() < tape->x());
        window->resize(380, 520);
        QTRY_VERIFY(depth->height() < tape->y() && depth->width() == tape->width());
        auto *orderButton = get("orderButton");
        QVERIFY(orderButton && orderButton->isVisible());
        QTRY_VERIFY(orderButton->mapToItem(tape, QPointF(0, orderButton->height())).y() < 0);
        capture(window, "tradeTapeNarrow");

        click("tapePause");
        QTRY_VERIFY(tape->property("paused").toBool());
        trading.m_wallet.clear();
        click("outcome1");
        QTRY_COMPARE(book.tokenId(), "12");
        QTRY_VERIFY(!tape->property("paused").toBool());
        QTRY_COMPARE(list->property("count").toInt(), 0);
        print("11", 2, true, 12);
        print("12", 3, false, 45);
        QTRY_COMPARE(list->property("count").toInt(), 1);
        QTRY_COMPARE(book.lastPrice(), 0.522);
        QCOMPARE(warnings.count(), 0);
    }

    void interaction()
    {
        TestNetwork net;
        MarketResolver resolver(net);
        Session session(resolver);
        OrderBook book;
        Trading trading(session, book);
        trading.m_firstRun = false;
        connect(&session, &Session::watch, &book, [&book](const QString &token, const QString &) {
            book.clear();
            book.m_tokenId = token;
            emit book.tokenIdChanged();
            book.handleMessage(snapshot(token));
        });

        AppLanguage language;
        language.select("ru");
        QQmlApplicationEngine engine;
        connect(&language, &AppLanguage::changed, &engine, &QQmlEngine::retranslate);
        QSignalSpy warnings(&engine, &QQmlEngine::warnings);
        engine.setInitialProperties({{"languagePrefs",QVariant::fromValue(&language)},
                                     {"session", QVariant::fromValue(&session)},
                                     {"trading", QVariant::fromValue(&trading)},
                                     {"book", QVariant::fromValue(&book)}});
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->showNormal();
        window->resize(832, 848);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto get = [window](const QString &name) { return itemByName(window->contentItem(), name); };
        auto click = [window](QQuickItem *item) {
            QVERIFY(item && item->isVisible());
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(item->boundingRect().center()).toPoint());
        };
        auto paste = [window](const QString &link) {
            QGuiApplication::clipboard()->setText(link);
            QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        };

        QVERIFY(get("marketUrl"));
        capture(window, "start");
        const QString url = "https://polymarket.com/event/test/lower";
        paste(url);
        QTRY_VERIFY(session.loading());
        QVERIFY(net.last);
        QCOMPARE(net.last->url().path(), "/events/slug/test");
        net.last->finish(200, eventData);
        QCOMPARE(session.activeLink(), url);
        QCOMPARE(session.marketIndex(), 1);
        QCOMPARE(book.tokenId(), "21");
        QCOMPARE(book.bestAsk(), 0.524);
        QTRY_COMPARE(get("streamStatus")->property("color").value<QColor>(),QColor("#44dea6"));
        QCOMPARE(get("balanceLabel")->property("funds").toString(),"—");
        QVERIFY(!get("centerButton"));
        QCOMPARE(get("appVersion")->property("text").toString(), "v" POLYBOOK_VERSION);
        QTest::qWait(75);
        capture(window, "book");
        auto *ladder = get("depthList");
        auto *chart = get("depthChart");
        QVERIFY(ladder && chart && chart->isVisible());
        QCOMPARE(chart->property("bidTotal").toDouble(), book.bids().last().toMap()["total"].toDouble());
        QCOMPARE(chart->property("askTotal").toDouble(), book.asks().last().toMap()["total"].toDouble());
        // The best bid and ask share the top row, on opposite sides of its midpoint.
        auto centered = [&] {
            auto *offer = get("ask0");
            auto *buy = get("bid0");
            if (!offer || !buy)
                return false;
            const auto left = buy->mapToItem(ladder, QPointF());
            const auto right = offer->mapToItem(ladder, QPointF());
            return qAbs(left.y()) < 1 && qAbs(right.y()) < 1 &&
                   qAbs(left.x()) < 1 && qAbs(right.x() - ladder->width() / 2) <= 1;
        };
        QTRY_COMPARE(ladder->property("count").toInt(), 29);
        QTRY_VERIFY_WITH_TIMEOUT(centered(), 1500);

        click(get("outcome1"));
        QCOMPARE(book.tokenId(), "22");
        click(get("markets"));
        QTest::qWait(80);
        capture(window, "popup");
        QTest::keyClick(window, Qt::Key_Up);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(session.marketIndex(), 0);
        QCOMPARE(book.tokenId(), "11");
        QCOMPARE(session.outcomeIndex(), 0);

        QTest::qWait(50); // Allow the token change to reset the viewport first.
        ladder->setProperty("contentY", 144.0);
        book.handleMessage(R"({"event_type":"price_change","price_changes":[
            {"asset_id":"11","price":"0.522","size":"139.72","side":"BUY"}]})");
        QTRY_COMPARE(book.bids().first().toMap()["size"].toDouble(), 139.72);
        QCOMPARE(ladder->property("contentY").toDouble(), 144.0);
        ladder->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Home);
        QTRY_VERIFY_WITH_TIMEOUT(centered(), 1500);

        paste("https://example.org/market/not-real");
        QTRY_VERIFY(!session.error().isEmpty());
        QCOMPARE(book.tokenId(), "11");
        QCOMPARE(session.activeLink(), url);
        capture(window, "error");

        paste("https://polymarket.com/market/price");
        QTRY_VERIFY(session.loading());
        net.last->finish(200, marketData);
        QCOMPARE(session.markets().size(), 1);
        QCOMPARE(book.tokenId(), "31");
        window->resize(536, 520);
        QTest::qWait(100);
        QTRY_VERIFY_WITH_TIMEOUT(centered(), 1500);
        capture(window, "compact");
        window->resize(380, 520);
        QTest::qWait(100);
        QTRY_VERIFY_WITH_TIMEOUT(centered(), 1500);
        QVERIFY(chart->isVisible());
        capture(window, "narrow");
        book.reconnect();
        QVERIFY(book.stale());
        QVERIFY(get("orderButton") && !get("orderButton")->isEnabled());
        QVERIFY(get("bid0") && !get("bid0")->isEnabled());
        capture(window, "stale");
        QCOMPARE(warnings.count(), 0);
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir isolated;
    if (!isolated.isValid()) return 1;
    qputenv("XDG_DATA_HOME", isolated.path().toUtf8());
    qputenv("XDG_CONFIG_HOME", isolated.path().toUtf8());
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("PolybookTest");
    QCoreApplication::setApplicationName("PolybookTest");
    QCoreApplication::setApplicationVersion(POLYBOOK_VERSION);
    QQuickStyle::setStyle("Basic");
    OrderBookTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "book_test.moc"

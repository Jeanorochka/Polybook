#include "applanguage.h"
#include "orderbook.h"
#include "session.h"
#include "trading.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QSslSocket>
#include <QSettings>
#include <QTemporaryDir>
#include <memory>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("Polybook");
    QCoreApplication::setOrganizationName("Polybook");
    const bool selfTest = app.arguments().value(1) == "--self-test";
    std::unique_ptr<QTemporaryDir> temporary;
    if (selfTest) {
        temporary = std::make_unique<QTemporaryDir>();
        if (!temporary->isValid()) return 2;
        QCoreApplication::setApplicationName("PolybookSelfTest");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, temporary->path());
    }
    QCoreApplication::setApplicationVersion(POLYBOOK_VERSION);
    QGuiApplication::setDesktopFileName("polybook");
    QGuiApplication::setWindowIcon(QIcon(":/ui/icon.png"));
    QQuickStyle::setStyle("Basic");

    MarketResolver resolver;
    Session session(resolver);
    OrderBook book;
    QObject::connect(&session, &Session::watch, &book, &OrderBook::subscribe);

    Trading trading(session, book);
    AppLanguage language;
    QQmlApplicationEngine engine;
    QObject::connect(&language, &AppLanguage::changed, &engine, &QQmlEngine::retranslate);
    engine.setInitialProperties({
        {"languagePrefs", QVariant::fromValue(&language)},
        {"session", QVariant::fromValue(&session)},
        {"trading", QVariant::fromValue(&trading)},
        {"book", QVariant::fromValue(&book)},
        {"initialLink", selfTest ? QString{} : app.arguments().value(1)}
    });
    engine.load(QUrl(QStringLiteral("qrc:/ui/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (selfTest) {
        app.processEvents();
        if (!QSslSocket::supportsSsl() || QGuiApplication::windowIcon().pixmap(32).isNull()) return 3;
        language.select("zh-CN");
        if (QCoreApplication::translate("Main", "Стакан заявок") != "订单簿") return 5;
        language.select("en");
        if (QCoreApplication::translate("Main", "Стакан заявок") != "Order book") return 6;
        return trading.testWorker() ? 0 : 7;
    }
    if (language.chosen())
        trading.startup();
    else
        QObject::connect(&language, &AppLanguage::changed, &trading, &Trading::startup, Qt::SingleShotConnection);
    return app.exec();
}

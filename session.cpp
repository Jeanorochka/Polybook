#include "session.h"

Session::Session(MarketResolver &resolver, QObject *parent)
    : QObject(parent), m_resolver(resolver)
{
    connect(&resolver, &MarketResolver::failed, this, [this](const QString &message) {
        m_pending.clear();
        m_error = message;
        emit requestChanged();
    });
    connect(&resolver, &MarketResolver::resolved, this,
            [this](const QString &title, const QList<MarketInfo> &markets, int selected) {
        if (!loading())
            return;
        if (selected < 0 || selected >= markets.size()) {
            m_pending.clear();
            m_error = tr("Для этого события нет открытых рынков.");
            emit requestChanged();
            return;
        }
        m_title = title;
        m_markets = markets;
        m_questions.clear();
        for (const MarketInfo &market : markets)
            m_questions << market.question;
        m_link = m_pending;
        m_pending.clear();
        m_error.clear();
        activate(selected, 0);
        emit requestChanged();
    });
}

QStringList Session::outcomes() const
{
    return m_market < 0 ? QStringList{} : m_markets.at(m_market).outcomes;
}

void Session::open(const QString &url)
{
    const QString link = url.trimmed();
    if (link.isEmpty() || link == m_pending)
        return;
    m_pending = link;
    m_error.clear();
    emit requestChanged();
    m_resolver.resolve(link);
}

void Session::cancel()
{
    m_resolver.cancel();
    m_pending.clear();
    m_error.clear();
    emit requestChanged();
}

void Session::selectMarket(int index)
{
    if (index >= 0 && index < m_markets.size() && index != m_market)
        activate(index, 0);
}

void Session::selectOutcome(int index)
{
    if (m_market >= 0 && index >= 0 && index < outcomes().size() && index != m_outcome)
        activate(m_market, index);
}

void Session::reconnect()
{
    if (m_market >= 0)
        activate(m_market, m_outcome);
}

void Session::activate(int market, int outcome)
{
    const auto &info = m_markets.at(market);
    m_market = market;
    m_outcome = outcome;
    emit watch(info.tokenIds.at(outcome), info.tickSize);
    emit selectionChanged();
}

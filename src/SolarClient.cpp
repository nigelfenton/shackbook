#include "SolarClient.h"

#include "Version.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QTimeZone>
#include <QUrl>
#include <QVector>

#include <algorithm>
#include <cmath>

namespace ShackBook {

namespace {

const char* kBase = "https://services.swpc.noaa.gov/";

// NOAA's time tags are UTC. Two of the three files give them with NO zone
// suffix ("2026-11-29T20:00:00"), and Qt reads a suffix-less ISO string as
// LOCAL time: in US Eastern that would make every figure look 5 hours newer
// than it is, and a stale one look current. The same trap as the POTA feed.
QDateTime utcFromTag(const QString& tag)
{
    QDateTime ts = QDateTime::fromString(tag.trimmed(), Qt::ISODate);
    if (ts.isValid() && ts.timeSpec() == Qt::LocalTime)
        ts.setTimeZone(QTimeZone::UTC);
    return ts.isValid() ? ts.toUTC() : QDateTime();
}

bool arrayFrom(const QByteArray& body, QJsonArray* arr, QString* error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (error) *error = QStringLiteral("JSON parse: %1").arg(pe.errorString());
        return false;
    }
    if (!doc.isArray()) {
        if (error) *error = QStringLiteral("not a JSON array");
        return false;
    }
    *arr = doc.array();
    return true;
}

// A JSON number, or a number sent as a string. NaN when it is neither.
double numberFrom(const QJsonValue& v)
{
    if (v.isDouble()) return v.toDouble();
    if (v.isString()) {
        bool ok = false;
        const double d = v.toString().trimmed().toDouble(&ok);
        if (ok) return d;
    }
    return std::nan("");
}

} // namespace

SolarClient::SolarClient(QObject* parent)
    : QObject(parent),
      m_nam(new QNetworkAccessManager(this)),
      m_pollTimer(new QTimer(this))
{
    connect(m_pollTimer, &QTimer::timeout, this, &SolarClient::refresh);
}

SolarClient::~SolarClient() = default;

bool SolarClient::active() const
{
    return m_pollTimer && m_pollTimer->isActive();
}

void SolarClient::start(int pollSec)
{
    if (pollSec < 300) pollSec = 300;
    m_pollTimer->start(pollSec * 1000);
    refresh();
}

void SolarClient::stop()
{
    m_pollTimer->stop();
}

void SolarClient::refresh()
{
    if (m_pending > 0) return;     // previous round still running
    for (QString& f : m_failed) f.clear();
    m_pending = 3;
    fetch(Flux, "products/summary/10cm-flux.json");
    fetch(Kp,   "products/noaa-planetary-k-index.json");
    fetch(Xray, "json/goes/primary/xrays-6-hour.json");
}

void SolarClient::fetch(Kind kind, const char* path)
{
    QNetworkRequest req(QUrl(QString::fromLatin1(kBase) + QString::fromLatin1(path)));
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("ShackBook/%1 (+https://github.com/nigelfenton/shackbook)")
                      .arg(versionString()));
    req.setRawHeader("Accept", "application/json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(20000);

    QNetworkReply* reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this,
            [this, kind, reply] { onReply(kind, reply); });
}

void SolarClient::onReply(Kind kind, QNetworkReply* reply)
{
    reply->deleteLater();
    static const char* names[] = { "solar flux", "K index", "X-ray" };

    QString error;
    if (reply->error() != QNetworkReply::NoError) {
        // The transfer timeout aborts the reply, which Qt reports as
        // "Operation canceled": nothing else here cancels one.
        error = Propagation::fetchReasonText(
            reply->error() == QNetworkReply::OperationCanceledError
                || reply->error() == QNetworkReply::TimeoutError,
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(),
            reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString(),
            reply->errorString(),
            reply->request().url().toString());
    } else {
        const QByteArray body = reply->readAll();
        switch (kind) {
        case Flux: parseFlux(body, &m_data, &error); break;
        case Kp:   parseKp(body,   &m_data, &error); break;
        case Xray: parseXray(body, &m_data, &error); break;
        }
    }
    if (!error.isEmpty())
        m_failed[kind] = error;

    if (--m_pending == 0) {
        // In file order, not reply order, so the same failure reads the
        // same way every time.
        QVector<Propagation::FetchFailure> failed;
        for (int k = 0; k < kKinds; ++k)
            if (!m_failed[k].isEmpty())
                failed.append({ QLatin1String(names[k]), m_failed[k] });
        emit updated(m_data, Propagation::fetchFailureText(failed, kKinds));
    }
}

// [{"flux":102,"time_tag":"2026-11-29T20:00:00"}]
bool SolarClient::parseFlux(const QByteArray& body, SolarData* out, QString* error)
{
    QJsonArray arr;
    if (!arrayFrom(body, &arr, error)) return false;

    // One entry today; take the newest if there are ever more.
    double    best = -1.0;
    QDateTime bestAt;
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        const double flux = numberFrom(o.value("flux"));
        const QDateTime at = utcFromTag(o.value("time_tag").toString());
        if (std::isnan(flux) || flux <= 0.0 || !at.isValid()) continue;
        if (!bestAt.isValid() || at > bestAt) { best = flux; bestAt = at; }
    }
    if (!bestAt.isValid()) {
        if (error) *error = QStringLiteral("no flux reading in the reply");
        return false;
    }
    if (error) error->clear();
    out->sfi   = best;
    out->sfiAt = bestAt;
    return true;
}

// [{"time_tag":"2026-11-30T12:00:00","Kp":0.67,"a_running":3,"station_count":8}, ...]
// oldest first, one entry per 3-hour period.
//
// a_running is NOT a daily A index: it is the single 3-hour a value that
// goes with that entry's Kp (0.67 -> 3, 2.00 -> 7). The A an operator means
// is the mean of eight of them, so that is what is computed here, from the
// last eight periods (a running 24 hours). With fewer than eight it is left
// unknown rather than averaged over a shorter span and called A.
bool SolarClient::parseKp(const QByteArray& body, SolarData* out, QString* error)
{
    QJsonArray arr;
    if (!arrayFrom(body, &arr, error)) return false;

    struct Row { QDateTime at; double kp; double a; };
    QVector<Row> rows;
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        const double kp = numberFrom(o.value("Kp"));
        const QDateTime at = utcFromTag(o.value("time_tag").toString());
        if (std::isnan(kp) || kp < 0.0 || kp > 9.0 || !at.isValid()) continue;
        rows.append({ at, kp, numberFrom(o.value("a_running")) });
    }
    if (rows.isEmpty()) {
        if (error) *error = QStringLiteral("no K reading in the reply");
        return false;
    }
    std::sort(rows.begin(), rows.end(),
              [](const Row& a, const Row& b) { return a.at < b.at; });

    if (error) error->clear();
    out->kp   = rows.last().kp;
    out->kpAt = rows.last().at;

    out->aIndex = -1;
    if (rows.size() >= 8) {
        double sum = 0.0;
        bool   ok  = true;
        for (int i = rows.size() - 8; i < rows.size(); ++i) {
            if (std::isnan(rows[i].a) || rows[i].a < 0.0) { ok = false; break; }
            sum += rows[i].a;
        }
        // The eight must really span a day: a gap in the table would make
        // this an average over something longer.
        const qint64 span = rows[rows.size() - 8].at.secsTo(rows.last().at);
        if (ok && span == 7 * 3 * 3600)
            out->aIndex = static_cast<int>(std::floor(sum / 8.0 + 0.5));
    }
    return true;
}

// [{"time_tag":"2026-11-30T16:05:00Z","satellite":18,"flux":5.1e-07,
//   "energy":"0.1-0.8nm", ...}, {... "energy":"0.05-0.4nm"}, ...]
// Two channels per minute. Flare classes are defined on the long one,
// 0.1-0.8 nm; the short channel reads about ten times lower and would turn
// every C flare into a B.
bool SolarClient::parseXray(const QByteArray& body, SolarData* out, QString* error)
{
    QJsonArray arr;
    if (!arrayFrom(body, &arr, error)) return false;

    double    best = -1.0;
    QDateTime bestAt;
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        if (o.value("energy").toString().trimmed() != QLatin1String("0.1-0.8nm")) continue;
        const double flux = numberFrom(o.value("flux"));
        const QDateTime at = utcFromTag(o.value("time_tag").toString());
        if (std::isnan(flux) || flux <= 0.0 || !at.isValid()) continue;
        if (!bestAt.isValid() || at > bestAt) { best = flux; bestAt = at; }
    }
    if (!bestAt.isValid()) {
        if (error) *error = QStringLiteral("no 0.1-0.8 nm X-ray reading in the reply");
        return false;
    }
    if (error) error->clear();
    out->xrayWm2 = best;
    out->xrayAt  = bestAt;
    return true;
}

} // namespace ShackBook

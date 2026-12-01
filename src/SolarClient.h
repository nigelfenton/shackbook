#pragma once

// SolarClient — fetches the space-weather figures the Propagation window
// explains, from NOAA's Space Weather Prediction Center.
//
// Three public JSON files, no key and no account:
//   products/summary/10cm-flux.json        the latest 10.7 cm solar flux
//   products/noaa-planetary-k-index.json   a week of 3-hour planetary K
//   json/goes/primary/xrays-6-hour.json    six hours of GOES X-ray flux
//
// Nothing is fetched until start() is called, and the owner only calls it
// while the Propagation window is open: a logbook that never opens the
// window never talks to NOAA.
//
// The figures move slowly (flux three times a day, K every three hours), so
// the default poll is every 15 minutes. A figure whose fetch fails keeps its
// last value and its last time; PropagationExplain decides when that has
// become too old to act on.

#include "PropagationExplain.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

namespace ShackBook {

class SolarClient : public QObject {
    Q_OBJECT
public:
    explicit SolarClient(QObject* parent = nullptr);
    ~SolarClient() override;

    // Start periodic polling and fetch once now. pollSec is clamped to at
    // least 5 minutes: the data does not change faster and the service is
    // a public one.
    void start(int pollSec = 900);
    void stop();
    bool active() const;

    // Fetch now, outside the timer. Does nothing if a fetch is in flight.
    void refresh();

    const SolarData& data() const { return m_data; }

    // Socket-free translations of one reply body each, so they can be tested
    // without the network. Each fills only its own fields of *out and
    // returns true; on a body it cannot use it returns false, sets *error
    // and leaves *out alone.
    static bool parseFlux(const QByteArray& body, SolarData* out, QString* error = nullptr);
    static bool parseKp(const QByteArray& body, SolarData* out, QString* error = nullptr);
    static bool parseXray(const QByteArray& body, SolarData* out, QString* error = nullptr);

signals:
    // One per fetch round, when all three replies are in. `data` holds the
    // newest figure known for each field; errorOrEmpty says what failed, in
    // the short words the status line shows (Propagation::fetchFailureText).
    void updated(const ShackBook::SolarData& data, const QString& errorOrEmpty);

private:
    enum Kind { Flux, Kp, Xray };
    static constexpr int kKinds = 3;
    void fetch(Kind kind, const char* path);
    void onReply(Kind kind, QNetworkReply* reply);

    QNetworkAccessManager* m_nam{nullptr};
    QTimer*                m_pollTimer{nullptr};
    int                    m_pending{0};
    QString                m_failed[kKinds];   // this round: why each file failed, empty if it did not
    SolarData              m_data;
};

} // namespace ShackBook

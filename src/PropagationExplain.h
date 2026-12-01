#pragma once

// PropagationExplain.h — turn the space-weather figures into plain words.
//
// The Propagation window (Tools → Propagation…) shows four numbers that most
// logbooks print bare: solar flux, K, A and the X-ray level. This header says
// what each one means for an HF operator today, and rates each band from
// 160 m to 10 m as Good, Fair or Poor, by day and after dark.
//
// ⚠ What this is NOT: a path prediction. It knows nothing about where the
//    other station is, the time of day at either end, the season or your
//    antenna. The ratings are the usual rules of thumb for the band as a
//    whole, and the window says so.
//
// The rules, in one place:
//   - Solar flux sets the starting rating: the higher the flux, the higher
//     the band that opens by day and the later 20 m stays open.
//   - K (geomagnetic activity) marks every rating down: one step at K 4-5,
//     two steps at K 6 or more.
//   - An X-ray flare marks DAYTIME ratings down, because the absorption is
//     on the sunlit side of the Earth: M class takes a step off 160 m to
//     20 m, X class takes two steps off every band. Night is untouched.
//   - A figure that is too old is not used to mark anything down, and is
//     named as old. A three-hour-old flare reading says nothing about now.
//
// Header-only, no SQL, no widgets, no network: see propagation_test.

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

#include <cmath>

namespace ShackBook {

// The figures as fetched. A negative number means "not known".
struct SolarData {
    double    sfi{-1.0};       // 10.7 cm solar flux, in solar flux units
    QDateTime sfiAt;
    double    kp{-1.0};        // planetary K for the latest 3-hour period, 0..9
    QDateTime kpAt;            // start of that period
    int       aIndex{-1};      // mean of the last eight 3-hour a values (24 h)
    double    xrayWm2{-1.0};   // GOES 0.1-0.8 nm X-ray flux, W/m²
    QDateTime xrayAt;

    bool hasSfi()  const { return sfi > 0.0; }
    bool hasKp()   const { return kp >= 0.0; }
    bool hasA()    const { return aIndex >= 0; }
    bool hasXray() const { return xrayWm2 > 0.0; }
};

namespace Propagation {

enum class Rating { Unknown, Poor, Fair, Good };

inline QString ratingText(Rating r)
{
    switch (r) {
    case Rating::Good: return QStringLiteral("Good");
    case Rating::Fair: return QStringLiteral("Fair");
    case Rating::Poor: return QStringLiteral("Poor");
    default:           return QStringLiteral("-");
    }
}

struct BandOutlook {
    QString band;                     // "20m"
    Rating  day{Rating::Unknown};
    Rating  night{Rating::Unknown};
};

struct Outlook {
    QString sfiWord;                  // "moderate"; empty when not known
    QString kWord;                    // "quiet"
    QString aWord;                    // "quiet"
    QString xrayClass;                // "B5.2"
    QStringList lines;                // one sentence per figure, then the best bets
    QVector<BandOutlook> bands;       // 160 m first, 10 m last
    QStringList stale;                // figures too old to act on: "K", "X-ray", ...
};

// How old a figure may be and still be believed. Flux is measured three
// times a day and moves slowly; K is published for 3-hour periods stamped
// at their START, so a current one is already 3 to 6 hours old; the X-ray
// level is per minute and a flare is over within the hour.
constexpr int kSfiMaxAgeSec  = 3 * 24 * 3600;
constexpr int kKpMaxAgeSec   = 9 * 3600;
constexpr int kXrayMaxAgeSec = 30 * 60;

// 0 very low (<70), 1 low (70-89), 2 moderate (90-119), 3 high (120-149),
// 4 very high (150+).
inline int sfiTier(double sfi)
{
    if (sfi < 70.0)  return 0;
    if (sfi < 90.0)  return 1;
    if (sfi < 120.0) return 2;
    if (sfi < 150.0) return 3;
    return 4;
}

inline QString sfiWord(double sfi)
{
    static const char* words[] = { "very low", "low", "moderate", "high", "very high" };
    return QString::fromLatin1(words[sfiTier(sfi)]);
}

// Kp comes in thirds (4.67 is "5-"). The whole number an operator quotes,
// and the one the storm scale uses, is the nearest: 4.67 counts as 5.
inline int kWhole(double kp) { return static_cast<int>(std::floor(kp + 0.5)); }

inline QString kWord(double kp)
{
    const int k = kWhole(kp);
    if (k <= 2) return QStringLiteral("quiet");
    if (k == 3) return QStringLiteral("unsettled");
    if (k == 4) return QStringLiteral("active");
    if (k == 5) return QStringLiteral("minor storm");
    if (k == 6) return QStringLiteral("moderate storm");
    return QStringLiteral("severe storm");
}

inline QString aWord(int a)
{
    if (a < 8)  return QStringLiteral("quiet");
    if (a < 16) return QStringLiteral("unsettled");
    if (a < 30) return QStringLiteral("active");
    if (a < 50) return QStringLiteral("minor storm");
    return QStringLiteral("major storm");
}

// 'A', 'B', 'C', 'M' or 'X' for a flux in W/m².
inline char xrayLetter(double wm2)
{
    if (wm2 >= 1e-4) return 'X';
    if (wm2 >= 1e-5) return 'M';
    if (wm2 >= 1e-6) return 'C';
    if (wm2 >= 1e-7) return 'B';
    return 'A';
}

// "B5.2", "M1.0", "X12.4". A value that would print as "B10.0" is "C1.0":
// the class is taken from the rounded figure, so the text never contradicts
// itself.
inline QString xrayClass(double wm2)
{
    if (wm2 <= 0.0) return {};
    static const char   letters[] = { 'A', 'B', 'C', 'M', 'X' };
    static const double bases[]   = { 1e-8, 1e-7, 1e-6, 1e-5, 1e-4 };
    int i = 0;
    for (int n = 4; n >= 0; --n) {
        if (wm2 >= bases[n]) { i = n; break; }
    }
    double mult = std::floor(wm2 / bases[i] * 10.0 + 0.5) / 10.0;
    if (mult >= 10.0 && i < 4) { ++i; mult = 1.0; }
    return QStringLiteral("%1%2").arg(QLatin1Char(letters[i])).arg(mult, 0, 'f', 1);
}

// The letter the operator is shown (after rounding), so the rule and the
// text agree at a class boundary.
inline char xrayShownLetter(double wm2)
{
    const QString c = xrayClass(wm2);
    return c.isEmpty() ? 'A' : c.at(0).toLatin1();
}

inline Rating markDown(Rating r, int steps)
{
    if (r == Rating::Unknown) return r;
    int v = static_cast<int>(r) - steps;
    if (v < static_cast<int>(Rating::Poor)) v = static_cast<int>(Rating::Poor);
    return static_cast<Rating>(v);
}

inline int kSteps(double kp)
{
    const int k = kWhole(kp);
    if (k >= 6) return 2;
    if (k >= 4) return 1;
    return 0;
}

inline bool isFresh(const QDateTime& at, const QDateTime& now, int maxAgeSec)
{
    return at.isValid() && at.secsTo(now) <= maxAgeSec;
}

namespace detail {

struct BandRule {
    const char* band;
    const char* day;      // one letter per flux tier: P, F or G
    const char* night;
    bool        lowBand;  // 160 m to 20 m: what an M-class flare absorbs
};

inline const BandRule* bandRules(int* count)
{
    static const BandRule rules[] = {
        //  band    day      night    low
        { "160m", "PPPPP", "GGFFF", true  },
        { "80m",  "PPPPP", "GGGGG", true  },
        { "40m",  "FFFFF", "GGGGG", true  },
        { "30m",  "FGGGG", "FGGGG", true  },
        { "20m",  "FGGGG", "PFFGG", true  },
        { "17m",  "FGGGG", "PPFFG", false },
        { "15m",  "PFGGG", "PPPFF", false },
        { "12m",  "PPFGG", "PPPPF", false },
        { "10m",  "PPFGG", "PPPPF", false },
    };
    *count = static_cast<int>(sizeof(rules) / sizeof(rules[0]));
    return rules;
}

inline Rating fromLetter(char c)
{
    return c == 'G' ? Rating::Good : c == 'F' ? Rating::Fair : Rating::Poor;
}

inline QString joinBands(const QStringList& b)
{
    if (b.isEmpty()) return {};
    if (b.size() == 1) return b.first();
    QStringList head = b;
    const QString last = head.takeLast();
    return head.join(QStringLiteral(", ")) + QStringLiteral(" and ") + last;
}

} // namespace detail

// Rate every band. With no flux figure, or only one that is days old, the
// ratings are all Unknown: there is nothing to start from, and a guess would
// look like a measurement.
inline QVector<BandOutlook> rate(const SolarData& d, const QDateTime& now)
{
    int n = 0;
    const detail::BandRule* rules = detail::bandRules(&n);

    const bool useSfi  = d.hasSfi()  && isFresh(d.sfiAt,  now, kSfiMaxAgeSec);
    const bool useK    = d.hasKp()   && isFresh(d.kpAt,   now, kKpMaxAgeSec);
    const bool useXray = d.hasXray() && isFresh(d.xrayAt, now, kXrayMaxAgeSec);
    const int  kDown   = useK ? kSteps(d.kp) : 0;
    const char flare   = useXray ? xrayShownLetter(d.xrayWm2) : 'A';

    QVector<BandOutlook> out;
    out.reserve(n);
    for (int i = 0; i < n; ++i) {
        BandOutlook b;
        b.band = QString::fromLatin1(rules[i].band);
        if (useSfi) {
            const int tier = sfiTier(d.sfi);
            b.day   = markDown(detail::fromLetter(rules[i].day[tier]),   kDown);
            b.night = markDown(detail::fromLetter(rules[i].night[tier]), kDown);
            if (flare == 'X')
                b.day = markDown(b.day, 2);
            else if (flare == 'M' && rules[i].lowBand)
                b.day = markDown(b.day, 1);
        }
        out.append(b);
    }
    return out;
}

// The whole outlook: a word for each figure, a sentence for each, the band
// ratings, and which figures were too old to act on.
inline Outlook explain(const SolarData& d, const QDateTime& now)
{
    Outlook o;
    o.bands = rate(d, now);

    // ── Solar flux ──
    const bool sfiFresh = d.hasSfi() && isFresh(d.sfiAt, now, kSfiMaxAgeSec);
    if (d.hasSfi() && !sfiFresh) {
        o.sfiWord = sfiWord(d.sfi);
        o.stale << QStringLiteral("Solar flux");
        o.lines << QStringLiteral("Solar flux %1 is days old, so the bands are not rated from it.")
                       .arg(QString::number(d.sfi, 'f', 0));
    } else if (d.hasSfi()) {
        o.sfiWord = sfiWord(d.sfi);
        const QString n = QString::number(d.sfi, 'f', 0);
        static const char* text[] = {
            "Solar flux %1 is very low: the bands above 20 m will mostly be closed. "
            "Work 20 m by day and 40 m and 80 m after dark.",
            "Solar flux %1 is low: 20 m and 17 m carry the daytime DX, 15 m opens "
            "on some days, 12 m and 10 m rarely.",
            "Solar flux %1 is moderate: 20 m to 15 m should open by day, with 12 m "
            "and 10 m opening now and then.",
            "Solar flux %1 is high: every band up to 10 m should open by day, and "
            "20 m can stay open after dark.",
            "Solar flux %1 is very high: 12 m and 10 m should be wide open by day "
            "and may stay open into the evening.",
        };
        o.lines << QString::fromLatin1(text[sfiTier(d.sfi)]).arg(n);
    } else {
        o.lines << QStringLiteral("No solar flux figure yet, so the bands cannot be rated.");
    }

    // ── K ──
    if (d.hasKp()) {
        o.kWord = kWord(d.kp);
        const int k = kWhole(d.kp);
        const bool fresh = isFresh(d.kpAt, now, kKpMaxAgeSec);
        QString s;
        if (k <= 2)
            s = QStringLiteral("K %1 is quiet: the Earth's magnetic field is calm, "
                               "so signals should be steady.");
        else if (k == 3)
            s = QStringLiteral("K %1 is unsettled: expect some fading, mostly on "
                               "paths that cross the far north or south.");
        else if (k == 4)
            s = QStringLiteral("K %1 is active: signals will be weaker and "
                               "fluttery, worst on paths over the poles.");
        else
            s = QStringLiteral("K %1 is a geomagnetic storm: HF is disturbed, "
                               "signals are weak and polar paths may be shut.");
        s = s.arg(k);
        if (!fresh) {
            o.stale << QStringLiteral("K");
        } else if (kSteps(d.kp) == 1) {
            s += QStringLiteral(" Every rating is marked down a step.");
        } else if (kSteps(d.kp) == 2) {
            s += QStringLiteral(" Every rating is marked down two steps.");
        }
        o.lines << s;
    }

    // ── A ──
    if (d.hasA()) {
        o.aWord = aWord(d.aIndex);
        QString s;
        if (d.aIndex < 8)
            s = QStringLiteral("A %1 says the last 24 hours were quiet.");
        else if (d.aIndex < 16)
            s = QStringLiteral("A %1 says the last 24 hours were unsettled: "
                               "the bands may still be a little down.");
        else if (d.aIndex < 30)
            s = QStringLiteral("A %1 says the last 24 hours were disturbed: "
                               "the bands can take a day to recover after K drops.");
        else
            s = QStringLiteral("A %1 says the last 24 hours were stormy: "
                               "expect poor conditions even if K has fallen back.");
        o.lines << s.arg(d.aIndex);
    }

    // ── X-ray ──
    if (d.hasXray()) {
        o.xrayClass = xrayClass(d.xrayWm2);
        const bool fresh = isFresh(d.xrayAt, now, kXrayMaxAgeSec);
        const char c = xrayShownLetter(d.xrayWm2);
        QString s;
        if (c == 'A' || c == 'B')
            s = QStringLiteral("X-ray %1: the Sun is quiet, with no flare absorption.");
        else if (c == 'C')
            s = QStringLiteral("X-ray %1: small flares only, with no real effect on HF.");
        else if (c == 'M')
            s = QStringLiteral("X-ray %1 is a moderate flare: the lower bands can "
                               "fade out on the sunlit side of the Earth for "
                               "minutes to an hour.");
        else
            s = QStringLiteral("X-ray %1 is a major flare: HF on the sunlit side "
                               "of the Earth may black out for an hour or more.");
        s = s.arg(o.xrayClass);
        if (!fresh) {
            o.stale << QStringLiteral("X-ray");
        } else if (c == 'M') {
            s += QStringLiteral(" Daytime ratings from 160 m to 20 m are marked down a step.");
        } else if (c == 'X') {
            s += QStringLiteral(" Every daytime rating is marked down two steps.");
        }
        o.lines << s;
    }

    // ── Best bets ──
    if (sfiFresh) {
        QStringList dayGood, nightGood, dayFair, nightFair;
        for (const BandOutlook& b : o.bands) {
            if (b.day == Rating::Good)   dayGood   << b.band;
            if (b.day == Rating::Fair)   dayFair   << b.band;
            if (b.night == Rating::Good) nightGood << b.band;
            if (b.night == Rating::Fair) nightFair << b.band;
        }
        auto part = [](const QString& when, const QStringList& good,
                       const QStringList& fair) {
            if (!good.isEmpty())
                return QStringLiteral("Best %1: %2.").arg(when, detail::joinBands(good));
            if (!fair.isEmpty())
                return QStringLiteral("Nothing rates Good %1; fair at best on %2.")
                    .arg(when, detail::joinBands(fair));
            return QStringLiteral("Nothing looks workable %1.").arg(when);
        };
        o.lines << part(QStringLiteral("by day"), dayGood, dayFair)
                       + QLatin1Char(' ')
                       + part(QStringLiteral("after dark"), nightGood, nightFair);
    }

    if (!o.stale.isEmpty()) {
        o.lines << QStringLiteral("Too old to act on, so not used in the ratings: %1.")
                       .arg(o.stale.join(QStringLiteral(", ")));
    }
    return o;
}

// ── The status line under the ratings ──────────────────────────────────────
//
// What the window says about the last fetch. These are words for an operator
// on a bad network day, so they are short: no address, and one reason said
// once when all three files failed the same way.

// Why one file could not be fetched. `errorString` is the network library's
// own text, which for a refused request is
// "Error transferring https://… - server replied: Service Unavailable":
// the address is ours and says nothing, so it is never shown.
inline QString fetchReasonText(bool timedOut, int httpStatus, const QString& httpReason,
                               const QString& errorString, const QString& url)
{
    if (timedOut)
        return QStringLiteral("no answer from the server");
    if (httpStatus >= 400) {
        const QString reason = httpReason.trimmed();
        return reason.isEmpty()
                   ? QStringLiteral("the server replied %1").arg(httpStatus)
                   : QStringLiteral("the server replied %1 %2").arg(httpStatus).arg(reason);
    }
    QString s = errorString;
    if (!url.isEmpty()) s.remove(url);
    s = s.simplified();
    return s.isEmpty() ? QStringLiteral("unknown error") : s;
}

struct FetchFailure {
    QString what;                     // "solar flux", "K index", "X-ray"
    QString why;                      // from fetchReasonText, or a parse error
};

// One round's failures as one phrase. `fetched` is how many files the round
// asked for. Every file failing for one reason gives the reason alone;
// otherwise the files are grouped by reason, in the order given.
inline QString fetchFailureText(const QVector<FetchFailure>& failed, int fetched)
{
    if (failed.isEmpty()) return QString();

    QStringList reasons;              // distinct, first seen first
    for (const FetchFailure& f : failed)
        if (!reasons.contains(f.why)) reasons << f.why;

    if (reasons.size() == 1 && failed.size() >= fetched)
        return reasons.first();

    QStringList groups;
    for (const QString& why : reasons) {
        QStringList names;
        for (const FetchFailure& f : failed)
            if (f.why == why) names << f.what;
        groups << QStringLiteral("%1 (%2)").arg(names.join(QStringLiteral(" and ")), why);
    }
    return groups.join(QStringLiteral("; "));
}

// The whole status line. `hhmm` is the UTC time of the fetch, `failure` is
// fetchFailureText (empty for success) and `haveFigure` says whether the
// window holds any figure at all: "the last figures received" is only true
// when there are some.
inline QString fetchStatusText(const QString& hhmm, const QString& failure, bool haveFigure)
{
    if (failure.isEmpty())
        return QStringLiteral("Fetched %1 UTC.").arg(hhmm);
    return QStringLiteral("Fetch at %1 UTC failed: %2. %3")
        .arg(hhmm, failure,
             haveFigure ? QStringLiteral("Showing the last figures received.")
                        : QStringLiteral("No figures received yet."));
}

} // namespace Propagation
} // namespace ShackBook

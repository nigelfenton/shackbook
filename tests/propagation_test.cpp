// propagation_test — the Propagation window's rules and the window itself.
//
//   1. The rules (PropagationExplain.h): solar flux sets the starting
//      rating; K marks every rating down; an X-ray flare marks DAYTIME
//      ratings down and leaves the night alone; a figure that is too old is
//      named and not acted on; with no flux nothing is rated at all.
//   2. The words: each figure gets a sentence that carries its number, and
//      the sentence agrees with the ratings beside it.
//   3. The window, headless (offscreen platform): the figures, the words and
//      the ratings reach the labels; showing and hiding it tells the owner,
//      which is what starts and stops the fetch.

#include "PropagationExplain.h"
#include "PropagationPanel.h"

#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QTimeZone>

#include <cstdio>

using namespace ShackBook;
using namespace ShackBook::Propagation;

namespace {

int failures = 0;

void check(bool cond, const char* what)
{
    std::printf("%s  %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond) ++failures;
}

const QDateTime kNow(QDate(2026, 11, 30), QTime(16, 10, 0), QTimeZone::UTC);

// Figures that are all current at kNow.
SolarData fresh(double sfi, double kp, double xray, int a = 5)
{
    SolarData d;
    d.sfi     = sfi;
    d.sfiAt   = kNow.addSecs(-20 * 3600);
    d.kp      = kp;
    d.kpAt    = kNow.addSecs(-4 * 3600);
    d.aIndex  = a;
    d.xrayWm2 = xray;
    d.xrayAt  = kNow.addSecs(-5 * 60);
    return d;
}

Rating dayOf(const QVector<BandOutlook>& b, const char* band)
{
    for (const auto& x : b) if (x.band == QLatin1String(band)) return x.day;
    return Rating::Unknown;
}

Rating nightOf(const QVector<BandOutlook>& b, const char* band)
{
    for (const auto& x : b) if (x.band == QLatin1String(band)) return x.night;
    return Rating::Unknown;
}

QString allLines(const Outlook& o) { return o.lines.join(QLatin1Char('\n')); }

void testWords()
{
    std::printf("-- words\n");
    check(sfiTier(69.9) == 0 && sfiTier(70) == 1 && sfiTier(89.9) == 1, "flux under 70 is very low, 70 to 89 low");
    check(sfiTier(90) == 2 && sfiTier(119.9) == 2, "flux 90 to 119 is moderate");
    check(sfiTier(120) == 3 && sfiTier(150) == 4, "flux 120 is high, 150 very high");
    check(sfiWord(102) == "moderate", "flux 102 reads moderate");

    check(kWhole(4.67) == 5 && kWhole(4.33) == 4, "Kp 4.67 counts as K 5, 4.33 as K 4");
    check(kWord(1.33) == "quiet" && kWord(3.0) == "unsettled" && kWord(4.0) == "active",
          "K words: quiet, unsettled, active");
    check(kWord(4.67) == "minor storm" && kWord(6.0) == "moderate storm" && kWord(8.0) == "severe storm",
          "K words: the storm levels");
    check(kSteps(3.33) == 0 && kSteps(3.67) == 1 && kSteps(5.33) == 1 && kSteps(5.67) == 2,
          "K marks down one step from 4, two from 6");

    check(aWord(7) == "quiet" && aWord(8) == "unsettled" && aWord(16) == "active"
              && aWord(30) == "minor storm" && aWord(50) == "major storm",
          "A words at each boundary");

    check(xrayClass(5.17e-7) == "B5.2", "5.17e-7 W/m2 is B5.2");
    check(xrayClass(1.0e-6) == "C1.0", "1e-6 is C1.0");
    check(xrayClass(2.34e-5) == "M2.3", "2.34e-5 is M2.3");
    check(xrayClass(1.24e-3) == "X12.4", "X has no ceiling: 1.24e-3 is X12.4");
    check(xrayClass(3.0e-8) == "A3.0", "3e-8 is A3.0");
    std::printf("      9.97e-7 prints as %s\n", qPrintable(xrayClass(9.97e-7)));
    check(xrayClass(9.97e-7) == "C1.0", "a value that rounds to B10.0 is shown as C1.0");
    check(xrayShownLetter(9.97e-6) == 'M', "... and the rule uses the letter that is shown");
    check(xrayClass(0.0).isEmpty() && xrayClass(-1.0).isEmpty(), "no reading gives no class");

    check(markDown(Rating::Good, 1) == Rating::Fair && markDown(Rating::Good, 2) == Rating::Poor,
          "marking down steps Good to Fair to Poor");
    check(markDown(Rating::Poor, 2) == Rating::Poor, "Poor is the floor");
    check(markDown(Rating::Unknown, 1) == Rating::Unknown, "an unrated band stays unrated");
}

void testFlux()
{
    std::printf("-- solar flux sets the start\n");
    const auto low = rate(fresh(65, 1.0, 3e-7), kNow);
    check(low.size() == 9 && low.first().band == "160m" && low.last().band == "10m",
          "nine bands, 160m first and 10m last");
    check(dayOf(low, "10m") == Rating::Poor && dayOf(low, "15m") == Rating::Poor,
          "very low flux: 10m and 15m are Poor by day");
    check(dayOf(low, "20m") == Rating::Fair && nightOf(low, "40m") == Rating::Good,
          "very low flux: 20m Fair by day, 40m Good after dark");

    const auto mod = rate(fresh(102, 1.0, 3e-7), kNow);
    check(dayOf(mod, "20m") == Rating::Good && dayOf(mod, "15m") == Rating::Good,
          "moderate flux: 20m and 15m Good by day");
    check(dayOf(mod, "10m") == Rating::Fair && nightOf(mod, "10m") == Rating::Poor,
          "moderate flux: 10m Fair by day, Poor after dark");
    check(dayOf(mod, "80m") == Rating::Poor && nightOf(mod, "80m") == Rating::Good,
          "80m is Poor by day and Good after dark");

    const auto high = rate(fresh(160, 1.0, 3e-7), kNow);
    check(dayOf(high, "10m") == Rating::Good && nightOf(high, "10m") == Rating::Fair,
          "very high flux: 10m Good by day and Fair after dark");
    check(nightOf(high, "20m") == Rating::Good, "very high flux: 20m stays Good after dark");
    check(nightOf(high, "160m") == Rating::Fair && nightOf(low, "160m") == Rating::Good,
          "160m after dark is better at low flux than at high");
}

void testKAndFlare()
{
    std::printf("-- K and flares mark it down\n");
    const auto quiet = rate(fresh(102, 1.0, 3e-7), kNow);

    const auto k4 = rate(fresh(102, 4.0, 3e-7), kNow);
    check(dayOf(k4, "20m") == Rating::Fair && nightOf(k4, "40m") == Rating::Fair,
          "K 4 takes one step off day and night alike");
    check(dayOf(k4, "10m") == Rating::Poor, "K 4 takes 10m from Fair to Poor");

    const auto k6 = rate(fresh(102, 6.0, 3e-7), kNow);
    check(dayOf(k6, "20m") == Rating::Poor && nightOf(k6, "80m") == Rating::Poor,
          "K 6 takes two steps off: Good becomes Poor");

    const auto k3 = rate(fresh(102, 3.0, 3e-7), kNow);
    check(dayOf(k3, "20m") == dayOf(quiet, "20m"), "K 3 marks nothing down");

    const auto m = rate(fresh(102, 1.0, 2.3e-5), kNow);
    check(dayOf(m, "20m") == Rating::Fair && dayOf(m, "40m") == Rating::Poor,
          "an M flare takes a step off the daytime low bands");
    check(dayOf(m, "15m") == Rating::Good, "an M flare leaves 15m by day alone");
    check(nightOf(m, "40m") == Rating::Good && nightOf(m, "20m") == nightOf(quiet, "20m"),
          "an M flare leaves the night ratings alone");

    const auto x = rate(fresh(160, 1.0, 1.5e-4), kNow);
    check(dayOf(x, "10m") == Rating::Poor && dayOf(x, "20m") == Rating::Poor,
          "an X flare takes two steps off every daytime band");
    check(nightOf(x, "20m") == Rating::Good, "an X flare leaves the night ratings alone");

    const auto both = rate(fresh(160, 4.0, 2.3e-5), kNow);
    check(dayOf(both, "20m") == Rating::Poor && dayOf(both, "15m") == Rating::Fair,
          "K 4 and an M flare add up on 20m by day, and only K applies to 15m");

    const auto c = rate(fresh(102, 1.0, 5e-6), kNow);
    check(dayOf(c, "40m") == dayOf(quiet, "40m"), "a C flare marks nothing down");
}

void testStale()
{
    std::printf("-- figures too old to act on\n");
    SolarData d = fresh(102, 6.0, 1.5e-4);
    check(dayOf(rate(d, kNow), "20m") == Rating::Poor, "with everything current, K 6 and an X flare bite");

    d.xrayAt = kNow.addSecs(-31 * 60);
    auto b = rate(d, kNow);
    check(dayOf(b, "15m") == Rating::Poor && nightOf(b, "40m") == Rating::Poor,
          "X-ray 31 minutes old: K 6 still applies");
    d.kpAt = kNow.addSecs(-10 * 3600);
    b = rate(d, kNow);
    check(dayOf(b, "20m") == Rating::Good && nightOf(b, "40m") == Rating::Good,
          "X-ray 31 minutes old and K 10 hours old: neither marks anything down");

    const Outlook o = explain(d, kNow);
    check(o.stale.contains("K") && o.stale.contains("X-ray") && !o.stale.contains("Solar flux"),
          "both are named as old, the flux is not");
    check(allLines(o).contains("Too old to act on") && !allLines(o).contains("marked down"),
          "the text says they were not used, and claims no mark-down");

    SolarData e = fresh(102, 1.0, 3e-7);
    e.xrayAt = kNow.addSecs(-30 * 60);
    e.kpAt   = kNow.addSecs(-9 * 3600);
    check(explain(e, kNow).stale.isEmpty(), "exactly at the limits they still count as current");

    SolarData f = fresh(102, 1.0, 3e-7);
    f.sfiAt = kNow.addSecs(-4 * 24 * 3600);
    const Outlook of = explain(f, kNow);
    check(dayOf(of.bands, "20m") == Rating::Unknown && nightOf(of.bands, "40m") == Rating::Unknown,
          "a flux figure four days old rates nothing");
    check(of.stale.contains("Solar flux") && !allLines(of).contains("Best by day"),
          "... is named as old, and no best bets are offered from it");
}

void testMissing()
{
    std::printf("-- missing figures\n");
    const Outlook none = explain(SolarData{}, kNow);
    bool allUnknown = true;
    for (const auto& b : none.bands)
        if (b.day != Rating::Unknown || b.night != Rating::Unknown) allUnknown = false;
    check(allUnknown, "with no figures at all, no band is rated");
    check(none.lines.size() == 1 && none.lines.first().contains("No solar flux"),
          "... and the only thing said is that there is no flux figure");
    check(ratingText(Rating::Unknown) == "-", "an unrated band shows a dash, not a word");

    SolarData d;
    d.sfi = 102; d.sfiAt = kNow.addSecs(-3600);
    const Outlook o = explain(d, kNow);
    check(dayOf(o.bands, "20m") == Rating::Good, "flux alone is enough to rate the bands");
    check(o.kWord.isEmpty() && o.xrayClass.isEmpty() && o.aWord.isEmpty(),
          "... and K, A and X-ray are left blank, not guessed");
    check(!allLines(o).contains("K ") && !allLines(o).contains("X-ray"),
          "... with no sentence about a figure that is not there");
}

void testSentences()
{
    std::printf("-- the sentences\n");
    const Outlook o = explain(fresh(102, 1.33, 5.17e-7, 5), kNow);
    const QString t = allLines(o);
    std::printf("%s\n", qPrintable(t));
    check(o.lines.size() == 5, "five lines: flux, K, A, X-ray, best bets");
    check(o.lines[0].contains("Solar flux 102 is moderate"), "the flux line carries the number and the word");
    check(o.lines[1].startsWith("K 1 is quiet"), "the K line shows the whole number");
    check(o.lines[2].startsWith("A 5 says the last 24 hours were quiet"), "the A line");
    check(o.lines[3].startsWith("X-ray B5.2: the Sun is quiet"), "the X-ray line carries the class");
    check(o.lines[4] == "Best by day: 30m, 20m, 17m and 15m. Best after dark: 80m, 40m and 30m.",
          "the best bets are exactly the bands rated Good");
    check(!t.contains("marked down"), "a quiet day claims no mark-down");

    const Outlook storm = explain(fresh(102, 6.33, 2.3e-5, 40), kNow);
    const QString ts = allLines(storm);
    check(ts.contains("K 6 is a geomagnetic storm") && ts.contains("Every rating is marked down two steps."),
          "K 6 says storm and says what it did to the ratings");
    check(ts.contains("X-ray M2.3 is a moderate flare")
              && ts.contains("Daytime ratings from 160 m to 20 m are marked down a step."),
          "an M flare says what it did to the ratings");
    check(ts.contains("A 40 says the last 24 hours were stormy"), "A 40 reads stormy");
    check(ts.contains("Nothing looks workable by day.") && ts.contains("Nothing looks workable after dark."),
          "when every band is Poor the best-bets line says so");

    const Outlook fair = explain(fresh(102, 4.0, 3e-7), kNow);
    check(allLines(fair).contains("Nothing rates Good by day; fair at best on"),
          "when nothing is Good the line offers the Fair bands instead");
    check(allLines(fair).contains("K 4 is active") && allLines(fair).contains("marked down a step"),
          "K 4 says active, the word beside the number, and one step");
    const Outlook k5 = explain(fresh(102, 4.67, 3e-7), kNow);
    check(k5.kWord == "minor storm" && allLines(k5).contains("K 5 is a geomagnetic storm")
              && allLines(k5).contains("marked down a step"),
          "Kp 4.67 reads K 5, a storm, one step");

    const Outlook x = explain(fresh(160, 1.0, 1.5e-4), kNow);
    check(allLines(x).contains("X-ray X1.5 is a major flare")
              && allLines(x).contains("Every daytime rating is marked down two steps."),
          "an X flare says what it did");
    check(allLines(x).contains("Solar flux 160 is very high"), "flux 160 reads very high");
}

QString labelText(const PropagationPanel& p, const char* name)
{
    auto* l = p.findChild<QLabel*>(QString::fromLatin1(name));
    return l ? l->text() : QStringLiteral("<no such label>");
}

void testWindow()
{
    std::printf("-- window\n");
    PropagationPanel panel;
    check(labelText(panel, "propSfi") == "-" && labelText(panel, "propDay_20m") == "-",
          "a new window shows dashes, not ratings");
    check(labelText(panel, "propExplain").contains("No solar flux"),
          "... and says there is no flux figure yet");

    panel.setData(fresh(102, 1.33, 5.17e-7, 5), kNow);
    check(labelText(panel, "propSfi") == "102" && labelText(panel, "propSfiWord") == "moderate",
          "flux and its word reach the window");
    check(labelText(panel, "propK") == "1" && labelText(panel, "propKWord") == "quiet", "K and its word");
    check(labelText(panel, "propA") == "5" && labelText(panel, "propAWord") == "quiet", "A and its word");
    check(labelText(panel, "propXray") == "B5.2" && labelText(panel, "propXrayWord") == "quiet",
          "X-ray class and its word");
    check(labelText(panel, "propXrayWhen") == "16:05 UTC", "a figure from today shows its time in UTC");
    check(labelText(panel, "propSfiWhen") == "29 Nov 20:10 UTC", "a figure from yesterday shows its date too");
    check(labelText(panel, "propDay_20m") == "Good" && labelText(panel, "propNight_20m") == "Fair",
          "20m: Good by day, Fair after dark");
    check(labelText(panel, "propDay_10m") == "Fair" && labelText(panel, "propDay_80m") == "Poor",
          "10m Fair and 80m Poor by day");
    check(labelText(panel, "propExplain").contains("Best by day: 30m, 20m, 17m and 15m."),
          "the explanation is on show");
    auto* day20 = panel.findChild<QLabel*>("propDay_20m");
    auto* day80 = panel.findChild<QLabel*>("propDay_80m");
    check(day20 && day80 && day20->styleSheet() != day80->styleSheet(),
          "Good and Poor are coloured differently");
    check(labelText(panel, "propCaveat").contains("not a forecast for one path"),
          "the window says what it is not");

    SolarData old = fresh(102, 6.0, 1.5e-4);
    old.xrayAt = kNow.addSecs(-2 * 3600);
    panel.setData(old, kNow);
    check(labelText(panel, "propXrayWhen") == "14:10 UTC (old)", "an old X-ray reading is marked old");
    check(labelText(panel, "propDay_15m") == "Poor" && labelText(panel, "propKWhen") == "12:10 UTC",
          "... while a current K 6 still marks the bands down");

    panel.setData(SolarData{}, kNow);
    check(labelText(panel, "propSfi") == "-" && labelText(panel, "propDay_20m") == "-"
              && labelText(panel, "propXrayWord").isEmpty(),
          "taking the figures away puts the dashes back");

    panel.setFetchError(QString());
    check(labelText(panel, "propStatus").startsWith("Fetched "), "a good fetch says when");
    // No figures on show here (taken away just above), so the line must not
    // claim to be showing any. testStatusLine covers the window with figures.
    panel.setFetchError(QStringLiteral("K index (Host not found)"));
    check(labelText(panel, "propStatus").contains("failed: K index (Host not found).")
              && labelText(panel, "propStatus").endsWith("No figures received yet."),
          "a failed fetch names what failed and does not claim figures it has not got");

    int shown = 0, hidden = 0, refresh = 0;
    QObject::connect(&panel, &PropagationPanel::shown,  [&] { ++shown; });
    QObject::connect(&panel, &PropagationPanel::hidden, [&] { ++hidden; });
    QObject::connect(&panel, &PropagationPanel::refreshRequested, [&] { ++refresh; });
    check(shown == 0, "building the window does not ask for a fetch");
    panel.show();
    QApplication::processEvents();
    check(shown == 1 && hidden == 0, "showing it tells the owner once");
    auto* btn = panel.findChild<QPushButton*>("propRefresh");
    if (btn) btn->click();
    check(btn && refresh == 1, "Refresh asks for a fetch");
    panel.hide();
    QApplication::processEvents();
    check(hidden == 1, "hiding it tells the owner, which stops the fetch");
}

// The status line: short, no address, and honest about having no figures.
void testStatusLine()
{
    std::printf("\n-- the status line --\n");
    const QString url = QStringLiteral("https://services.swpc.noaa.gov/products/summary/10cm-flux.json");

    const QString http = fetchReasonText(false, 503, QStringLiteral("Service Unavailable"),
        QStringLiteral("Error transferring %1 - server replied: Service Unavailable").arg(url), url);
    check(http == QStringLiteral("the server replied 503 Service Unavailable"),
          "an HTTP failure gives the status and its words");
    check(!http.contains(QStringLiteral("http")), "and never the address");
    check(fetchReasonText(false, 404, QString(), QStringLiteral("x"), url)
              == QStringLiteral("the server replied 404"),
          "an HTTP failure with no words gives the status alone");
    check(fetchReasonText(true, 0, QString(), QStringLiteral("Operation canceled"), url)
              == QStringLiteral("no answer from the server"),
          "a timeout says there was no answer, not 'Operation canceled'");
    check(fetchReasonText(false, 0, QString(), QStringLiteral("Connection closed"), url)
              == QStringLiteral("Connection closed"),
          "any other network failure keeps the library's words");
    check(fetchReasonText(false, 0, QString(), QStringLiteral("Could not reach %1 today").arg(url), url)
              == QStringLiteral("Could not reach today"),
          "with the address taken out of them");
    check(!fetchReasonText(false, 0, QString(), QString(), url).isEmpty(),
          "an empty reason is still named");

    const QString a = QStringLiteral("the server replied 503 Service Unavailable");
    const QString b = QStringLiteral("Connection closed");
    check(fetchFailureText({}, 3).isEmpty(), "no failures, no text");
    check(fetchFailureText({ { "solar flux", a }, { "K index", a }, { "X-ray", a } }, 3) == a,
          "all three failing the same way gives the reason once");
    check(fetchFailureText({ { "K index", a } }, 3) == QStringLiteral("K index (%1)").arg(a),
          "one failing names it");
    check(fetchFailureText({ { "solar flux", a }, { "X-ray", a } }, 3)
              == QStringLiteral("solar flux and X-ray (%1)").arg(a),
          "two failing the same way share one reason");
    check(fetchFailureText({ { "solar flux", a }, { "K index", b }, { "X-ray", a } }, 3)
              == QStringLiteral("solar flux and X-ray (%1); K index (%2)").arg(a, b),
          "different reasons are grouped, each said once");

    check(fetchStatusText(QStringLiteral("04:00"), QString(), true) == QStringLiteral("Fetched 04:00 UTC."),
          "a good fetch gives the time");
    check(fetchStatusText(QStringLiteral("04:00"), a, true)
              == QStringLiteral("Fetch at 04:00 UTC failed: %1. Showing the last figures received.").arg(a),
          "a failed fetch with figures on show says they are the last received");
    check(fetchStatusText(QStringLiteral("04:00"), a, false)
              == QStringLiteral("Fetch at 04:00 UTC failed: %1. No figures received yet.").arg(a),
          "a failed FIRST fetch does not claim to show figures");

    // The window picks the right ending from what it holds.
    PropagationPanel panel;
    auto* status = panel.findChild<QLabel*>(QStringLiteral("propStatus"));
    panel.setData(SolarData{}, kNow);
    panel.setFetchError(a);
    check(status && status->text().endsWith(QStringLiteral("No figures received yet.")),
          "window with no figures: a failure says none were received");
    panel.setData(fresh(102, 1, 3.4e-7), kNow);
    panel.setFetchError(a);
    check(status && status->text().endsWith(QStringLiteral("Showing the last figures received.")),
          "window with figures: a failure says it shows the last ones");
    check(status && !status->text().contains(QStringLiteral("http")),
          "and the status line carries no address");
    panel.setFetchError(QString());
    check(status && status->text().startsWith(QStringLiteral("Fetched ")),
          "a good fetch afterwards clears the failure");
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);

    testWords();
    testFlux();
    testKAndFlare();
    testStale();
    testMissing();
    testSentences();
    testWindow();
    testStatusLine();

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED",
                failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

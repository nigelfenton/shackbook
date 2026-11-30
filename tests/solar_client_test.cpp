// solar_client_test — NOAA's space-weather replies turned into figures.
//
// ⭐ The cases this exists for:
//   - The flux and K files give their times in UTC with NO zone suffix. Read
//     as local time, a figure looks newer by the PC's offset west of UTC
//     (5 h in US Eastern), so a stale K would pass as current.
//   - `a_running` is the 3-hour a value that goes with one Kp, not a daily
//     A. The A shown is the mean of the last eight, and is left unknown when
//     there are not eight consecutive periods to average.
//   - The X-ray file carries two channels per minute. Flare classes are
//     defined on 0.1-0.8 nm; the 0.05-0.4 nm channel reads far lower.
//
// A reply that cannot be used is an error and leaves the earlier figures
// alone: one failed fetch must not blank a window that had good numbers.
//
// The bodies below copy the shape of real replies (services.swpc.noaa.gov,
// 2026-11-30).

#include "SolarClient.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QTimeZone>

#include <cstdio>
#include <cstdlib>

using namespace ShackBook;

namespace {

int failures = 0;

void check(bool cond, const char* what)
{
    std::printf("%s  %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond) ++failures;
}

QDateTime utc(int y, int mo, int d, int h, int mi, int s = 0)
{
    return QDateTime(QDate(y, mo, d), QTime(h, mi, s), QTimeZone::UTC);
}

const char* kFlux = R"([{"flux":102,"time_tag":"2026-11-29T20:00:00"}])";

// Nine 3-hour periods, oldest first. The last eight a values are
// 6,4,7,5,5,3,2,4 = 36, mean 4.5, shown as 5. Including the first (27) the
// mean of nine would be 7.
const char* kKp = R"([
 {"time_tag":"2026-11-29T12:00:00","Kp":4.00,"a_running":27,"station_count":8},
 {"time_tag":"2026-11-29T15:00:00","Kp":1.67,"a_running":6,"station_count":8},
 {"time_tag":"2026-11-29T18:00:00","Kp":1.00,"a_running":4,"station_count":8},
 {"time_tag":"2026-11-29T21:00:00","Kp":2.00,"a_running":7,"station_count":8},
 {"time_tag":"2026-11-30T00:00:00","Kp":1.33,"a_running":5,"station_count":8},
 {"time_tag":"2026-11-30T03:00:00","Kp":1.33,"a_running":5,"station_count":8},
 {"time_tag":"2026-11-30T06:00:00","Kp":0.67,"a_running":3,"station_count":8},
 {"time_tag":"2026-11-30T09:00:00","Kp":0.33,"a_running":2,"station_count":8},
 {"time_tag":"2026-11-30T12:00:00","Kp":1.00,"a_running":4,"station_count":8}
])";

// Two minutes, two channels each, the newer minute FIRST so "last entry in
// the file" would be the wrong answer.
const char* kXray = R"([
 {"time_tag": "2026-11-30T16:05:00Z", "satellite": 18, "flux": 1.36e-08,
  "observed_flux": 9.37e-08, "energy": "0.05-0.4nm"},
 {"time_tag": "2026-11-30T16:05:00Z", "satellite": 18, "flux": 5.17e-07,
  "observed_flux": 5.71e-07, "energy": "0.1-0.8nm"},
 {"time_tag": "2026-11-30T16:04:00Z", "satellite": 18, "flux": 9.90e-09,
  "observed_flux": 3.89e-08, "energy": "0.05-0.4nm"},
 {"time_tag": "2026-11-30T16:04:00Z", "satellite": 18, "flux": 3.11e-07,
  "observed_flux": 3.40e-07, "energy": "0.1-0.8nm"}
])";

} // namespace

int main(int argc, char** argv)
{
    // Put the process west of UTC where the platform honours TZ (Linux and
    // macOS), so the suffix-less cases cannot pass by the build machine
    // happening to run in UTC. Windows ignores TZ and uses the system zone.
#ifndef _WIN32
    setenv("TZ", "America/New_York", 1);
    tzset();
#endif
    QCoreApplication app(argc, argv);

    std::printf("-- solar flux\n");
    SolarData d;
    QString err = QStringLiteral("stale");
    check(SolarClient::parseFlux(kFlux, &d, &err) && err.isEmpty(), "a good flux reply parses and clears the error");
    check(d.sfi == 102.0, "flux is 102");
    std::printf("      time_tag \"2026-11-29T20:00:00\" came out as %s\n",
                qPrintable(d.sfiAt.toString(Qt::ISODate)));
    check(d.sfiAt == utc(2026, 11, 29, 20, 0), "a time with no zone suffix is that instant in UTC, not local time");
    check(!d.hasKp() && !d.hasXray() && !d.hasA(), "the flux reply fills only the flux");

    SolarData s;
    check(SolarClient::parseFlux(R"([{"flux":"118","time_tag":"2026-11-29T20:00:00Z"}])", &s) && s.sfi == 118.0,
          "a flux sent as a string is read as a number");
    check(s.sfiAt == utc(2026, 11, 29, 20, 0), "a Z suffix is honoured");

    std::printf("-- K and A\n");
    check(SolarClient::parseKp(kKp, &d, &err) && err.isEmpty(), "a good K reply parses");
    check(d.kp == 1.0 && d.kpAt == utc(2026, 11, 30, 12, 0), "K is the newest period's, with its UTC start time");
    std::printf("      A from the last eight periods = %d\n", d.aIndex);
    check(d.aIndex == 5, "A is the mean of the LAST EIGHT a values (4.5, shown as 5), not all nine and not the last one");
    check(d.sfi == 102.0, "the K reply leaves the flux alone");

    SolarData shortDay;
    check(SolarClient::parseKp(R"([
        {"time_tag":"2026-11-30T09:00:00","Kp":0.33,"a_running":2},
        {"time_tag":"2026-11-30T12:00:00","Kp":2.67,"a_running":12}])", &shortDay)
              && shortDay.kp == 2.67 && !shortDay.hasA(),
          "with fewer than eight periods K is given and A is left unknown");

    // Eight entries, but one 3-hour period is missing from the middle, so
    // they span 24 hours rather than 21.
    SolarData gap;
    check(SolarClient::parseKp(R"([
        {"time_tag":"2026-11-29T12:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-29T15:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-29T18:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-30T00:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-30T03:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-30T06:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-30T09:00:00","Kp":1.00,"a_running":4},
        {"time_tag":"2026-11-30T12:00:00","Kp":1.00,"a_running":4}])", &gap)
              && gap.hasKp() && !gap.hasA(),
          "eight entries with a period missing among them give no A");

    SolarData unordered;
    check(SolarClient::parseKp(R"([
        {"time_tag":"2026-11-30T12:00:00","Kp":3.00,"a_running":15},
        {"time_tag":"2026-11-30T09:00:00","Kp":0.33,"a_running":2}])", &unordered)
              && unordered.kp == 3.0 && unordered.kpAt == utc(2026, 11, 30, 12, 0),
          "the newest period wins whatever order the file is in");

    std::printf("-- X-ray\n");
    check(SolarClient::parseXray(kXray, &d, &err) && err.isEmpty(), "a good X-ray reply parses");
    std::printf("      X-ray = %.3g W/m2 at %s\n", d.xrayWm2, qPrintable(d.xrayAt.toString(Qt::ISODate)));
    check(d.xrayWm2 == 5.17e-07, "the 0.1-0.8 nm channel is used, not 0.05-0.4 nm");
    check(d.xrayAt == utc(2026, 11, 30, 16, 5), "the newest minute is used, though it comes first in the file");
    check(Propagation::xrayClass(d.xrayWm2) == "B5.2", "which reads B5.2");
    check(d.kp == 1.0 && d.sfi == 102.0, "the X-ray reply leaves K and flux alone");

    std::printf("-- replies that cannot be used\n");
    const SolarData before = d;
    QString e1;
    check(!SolarClient::parseFlux("<html>502 Bad Gateway</html>", &d, &e1) && !e1.isEmpty(),
          "a flux body that is not JSON is an error");
    QString e2;
    check(!SolarClient::parseKp(R"({"not":"an array"})", &d, &e2) && !e2.isEmpty(),
          "a K body that is an object, not an array, is an error");
    QString e3;
    check(!SolarClient::parseXray("[]", &d, &e3) && !e3.isEmpty(),
          "an empty X-ray array is an error: there is no reading in it");
    QString e4;
    check(!SolarClient::parseXray(R"([{"time_tag":"2026-11-30T16:05:00Z","flux":1.3e-08,"energy":"0.05-0.4nm"}])", &d, &e4)
              && !e4.isEmpty(),
          "an X-ray reply with only the short channel is an error, not a wrong class");
    QString e5;
    check(!SolarClient::parseFlux(R"([{"flux":0,"time_tag":"2026-11-29T20:00:00"}])", &d, &e5) && !e5.isEmpty(),
          "a flux of zero is not a reading");
    QString e6;
    check(!SolarClient::parseKp(R"([{"time_tag":"2026-11-30T12:00:00","Kp":null,"a_running":null}])", &d, &e6)
              && !e6.isEmpty(),
          "a K entry with a null Kp is not a reading");
    QString e7;
    check(!SolarClient::parseFlux(R"([{"flux":102,"time_tag":"not a time"}])", &d, &e7) && !e7.isEmpty(),
          "a reading with no usable time is refused: its age could not be judged");
    check(d.sfi == before.sfi && d.sfiAt == before.sfiAt && d.kp == before.kp
              && d.aIndex == before.aIndex && d.xrayWm2 == before.xrayWm2 && d.xrayAt == before.xrayAt,
          "every failed reply left the earlier figures exactly as they were");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED",
                failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

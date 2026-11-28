// pota_client_test — the POTA feed's translation into spots.
//
// ⭐ The case this exists for: the feed gives spotTime in UTC with NO zone
//    suffix. Read as local time, a spot looks newer by the PC's offset west
//    of UTC (5 h in US Eastern) and stays in the index that much longer than
//    its 30 minutes. The time must come out as the UTC instant it states,
//    whatever zone the PC is in.
//
// Also: frequency arrives as a STRING in kHz; an entry with no activator or
// no frequency is skipped, not emitted half-filled; a body that is not a JSON
// array is an error, not an empty poll.
//
// The bodies below copy the shape of a real reply (api.pota.app/spot/activator,
// 2026-11-28).

#include "PotaClient.h"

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

const char* kBody = R"([
 {"spotId": 1, "activator": "kq4evk", "frequency": "7074", "mode": "FT8",
  "reference": "US-9935", "name": "Some Park", "locationDesc": "US-VA",
  "comments": "cq", "spotTime": "2026-11-28T02:07:27", "expire": 1800},
 {"spotId": 2, "activator": "CA2JTP", "frequency": "7100", "mode": "",
  "reference": "CL-0215", "spotTime": "2026-11-28T02:00:01"},
 {"spotId": 3, "activator": "", "frequency": "14250", "mode": "SSB",
  "spotTime": "2026-11-28T02:00:00"},
 {"spotId": 4, "activator": "W1AW", "frequency": "", "mode": "SSB",
  "spotTime": "2026-11-28T02:00:00"},
 {"spotId": 5, "activator": "G0JKN", "frequency": "14285.5", "mode": "SSB",
  "spotTime": "2026-11-28T02:10:00Z"},
 {"spotId": 6, "activator": "F4ABC", "frequency": "14044", "mode": "CW",
  "spotTime": "2026-11-28T04:10:00+02:00"}
])";

QDateTime utc(int y, int mo, int d, int h, int mi, int s)
{
    return QDateTime(QDate(y, mo, d), QTime(h, mi, s), QTimeZone::UTC);
}

} // namespace

int main(int argc, char** argv)
{
    // Put the process west of UTC where the platform honours TZ (Linux and
    // macOS), so the suffix-less case cannot pass by the build machine
    // happening to run in UTC. Windows ignores TZ and uses the system zone.
#ifndef _WIN32
    setenv("TZ", "America/New_York", 1);
    tzset();
#endif
    QCoreApplication app(argc, argv);

    QString error = QStringLiteral("stale");
    const QVector<SpotData> spots = PotaClient::spotsFromJson(kBody, &error);

    check(error.isEmpty(), "a good body clears the error");
    check(spots.size() == 4, "4 spots: the one with no activator and the one with no frequency are skipped");
    if (spots.size() != 4) {
        std::printf("\nFAILED (%d failures, cannot continue)\n", failures + 1);
        return 1;
    }

    const SpotData& a = spots[0];
    check(a.call == "KQ4EVK", "activator is upper-cased");
    check(a.freqMhz == 7.074, "a string frequency in kHz becomes MHz");
    check(a.mode == "FT8", "mode is carried");
    check(a.source == "POTA", "source says POTA");
    check(a.comment.contains("US-9935") && a.comment.contains("Some Park"),
          "the comment carries the park reference and name");
    check(a.lifetimeSec == 1800, "lifetime is 30 minutes");

    std::printf("      spotTime \"2026-11-28T02:07:27\" came out as %s\n",
                qPrintable(a.receivedAt.toUTC().toString(Qt::ISODate)));
    check(a.receivedAt == utc(2026, 11, 28, 2, 7, 27),
          "a spotTime with no zone suffix is that instant in UTC, not local time");
    // What the index's purge sees: 31 minutes later the spot must be past
    // its lifetime, and 29 minutes later it must not be.
    check(a.receivedAt.secsTo(utc(2026, 11, 28, 2, 38, 27)) > a.lifetimeSec,
          "... so 31 minutes on it is past its lifetime");
    check(a.receivedAt.secsTo(utc(2026, 11, 28, 2, 36, 27)) <= a.lifetimeSec,
          "... and 29 minutes on it is not");

    check(spots[1].call == "CA2JTP" && spots[1].mode.isEmpty(), "an empty mode stays empty");
    check(spots[1].receivedAt == utc(2026, 11, 28, 2, 0, 1), "second suffix-less time is UTC too");

    check(spots[2].freqMhz == 14.2855, "a fractional kHz frequency is kept");
    check(spots[2].receivedAt == utc(2026, 11, 28, 2, 10, 0), "a Z suffix is honoured");
    check(spots[3].receivedAt == utc(2026, 11, 28, 2, 10, 0), "an explicit +02:00 offset is honoured");

    QString err2;
    check(PotaClient::spotsFromJson("{\"not\":\"an array\"}", &err2).isEmpty() && !err2.isEmpty(),
          "an object instead of an array is an error");
    QString err3;
    check(PotaClient::spotsFromJson("<html>502</html>", &err3).isEmpty() && !err3.isEmpty(),
          "a body that is not JSON is an error");
    QString err4 = QStringLiteral("stale");
    check(PotaClient::spotsFromJson("[]", &err4).isEmpty() && err4.isEmpty(),
          "an empty array is no spots and no error");

    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED",
                failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

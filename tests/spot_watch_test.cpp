// spot_watch_test — the Wanted Calls match rule and its window.
//
//   1. The rule (SpotWatch.h): a plain entry matches the call and its
//      portable forms but nothing merely similar; a '*' stands for any run
//      of characters, anywhere in the entry (starts with, ends with,
//      contains, gap in the middle); a pattern with fewer than two real
//      characters and an empty slot match nothing; changing a call drops
//      the sighting that belonged to the old one.
//   2. The window, headless (offscreen platform): a matching spot flashes
//      its row, enables Tune and shows the frequency; a spot nobody asked
//      for changes nothing; Tune emits exactly the held spot and stops the
//      flash; a re-spot on a new frequency replaces the held one; a quiet
//      re-check records without flashing; editing a call clears the row.

#include "SpotWatch.h"
#include "SpotWatchPanel.h"

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimeZone>

#include <cstdio>

using namespace ShackBook;

namespace {

int failures = 0;

void check(bool cond, const char* what)
{
    std::printf("%s  %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond) ++failures;
}

SpotData spot(const char* call, double mhz, const char* mode = "")
{
    SpotData s;
    s.call    = QString::fromLatin1(call);
    s.freqMhz = mhz;
    s.mode    = QString::fromLatin1(mode);
    s.spotter = QStringLiteral("K1ABC");
    s.source  = QStringLiteral("test");
    return s;
}

void testRule()
{
    std::printf("-- rule\n");
    check(SpotWatch::normalise(" g0jkn ") == "G0JKN", "normalise upper-cases and trims");
    check(SpotWatch::baseCall("W1AW/4") == "W1AW", "base of W1AW/4 is W1AW");
    check(SpotWatch::baseCall("F/G0JKN") == "G0JKN", "base of F/G0JKN is G0JKN");
    check(SpotWatch::baseCall("G0JKN/P") == "G0JKN", "base of G0JKN/P is G0JKN");
    check(SpotWatch::baseCall("G0JKN") == "G0JKN", "base of a plain call is itself");

    check(SpotWatch::matches("G0JKN", "G0JKN"), "exact call matches");
    check(SpotWatch::matches("G0JKN", "G0JKN/P"), "plain entry matches /P");
    check(SpotWatch::matches("G0JKN", "F/G0JKN"), "plain entry matches a prefixed form");
    check(!SpotWatch::matches("G0JKN", "G0JKNA"), "longer call does NOT match");
    check(!SpotWatch::matches("G0JKN", "G0JK"), "shorter call does NOT match");
    check(!SpotWatch::matches("G0JKN/P", "G0JKN"), "a /P entry does NOT match the plain call");
    check(SpotWatch::matches("G0JKN/P", "G0JKN/P"), "a /P entry matches /P");
    check(SpotWatch::matches("VP8*", "VP8LP"), "prefix entry matches");
    check(SpotWatch::matches("VP8*", "VP8LP/P"), "prefix entry matches a portable form");
    check(SpotWatch::matches("G0*", "F/G0JKN"), "prefix entry matches through the base call");
    check(!SpotWatch::matches("VP8*", "VP9AA"), "prefix entry does NOT match another prefix");
    check(!SpotWatch::matches("*", "G0JKN"), "a bare * matches nothing");

    // The partly-copied call: a star anywhere.
    check(SpotWatch::matches("*JTP", "CA2JTP"), "*JTP matches a call ending JTP");
    check(SpotWatch::matches("*JTP", "CA2JTP/P"), "*JTP matches through the base call of a portable form");
    check(!SpotWatch::matches("*JTP", "CA2JTPX"), "*JTP does NOT match a call that only contains JTP");
    check(!SpotWatch::matches("*JTP", "CA2JTQ"), "*JTP does NOT match a different ending");
    check(SpotWatch::matches("*JTP*", "CA2JTPX"), "*JTP* matches JTP anywhere");
    check(SpotWatch::matches("*JTP*", "JTP1A"), "*JTP* matches JTP at the start");
    check(!SpotWatch::matches("*JTP*", "CA2JT"), "*JTP* does NOT match without all three letters");
    check(SpotWatch::matches("CA*TP", "CA2JTP"), "CA*TP matches across a gap");
    check(SpotWatch::matches("CA*TP", "CATP"), "... a gap may be empty");
    check(!SpotWatch::matches("CA*TP", "CA2JTPX"), "CA*TP does NOT match a longer ending");
    check(!SpotWatch::matches("CA*TP", "XCA2JTP"), "CA*TP does NOT match a longer beginning");
    check(SpotWatch::matches("C*2*P", "CA2JTP"), "two stars in one pattern work");
    check(SpotWatch::matches("**JTP", "CA2JTP"), "doubled stars behave as one");
    check(SpotWatch::matches("*TPT*TP", "ATPTXTP") && !SpotWatch::matches("*TPT*TP", "ATPTP"),
          "a star that must give characters back still decides correctly");
    check(!SpotWatch::matches("JTP", "CA2JTP"), "a fragment WITHOUT a star is a whole call, not a pattern");

    // Too little to go on: unusable, and said to be.
    check(!SpotWatch::matches("*A", "W1AA"), "one real character is too short to match");
    check(!SpotWatch::matches("V*", "VP8LP"), "... as a prefix too");
    check(!SpotWatch::matches("**", "G0JKN"), "only stars matches nothing");
    check(SpotWatch::matches("*AA", "W1AA"), "two real characters is enough");
    check(!SpotWatch::isUsable("*A") && !SpotWatch::isUsable("*") && !SpotWatch::isUsable(""),
          "isUsable is false for a too-short pattern, a bare star and an empty slot");
    check(SpotWatch::isUsable("*AA") && SpotWatch::isUsable("G0JKN") && SpotWatch::isUsable("K"),
          "isUsable is true for a two-character pattern and for any plain call");
    check(!SpotWatch::matches("", "G0JKN"), "an empty entry matches nothing");

    SpotWatch w;
    const QDateTime t0 = QDateTime::fromSecsSinceEpoch(1'800'000'000, QTimeZone::UTC);
    w.setCalls({"g0jkn", "", "VP8*", "EXTRA"});
    check(w.calls() == QStringList({"G0JKN", "", "VP8*"}), "three slots kept in position, a fourth ignored");
    check(w.offer(spot("W1AW", 14.025), t0) == -1, "an unwanted spot is not recorded");
    check(!w.entry(0).seen && !w.entry(2).seen, "... and leaves every slot unseen");
    check(w.offer(spot("G0JKN/P", 14.025, "CW"), t0) == 0, "a wanted spot lands in its slot");
    check(w.entry(0).seen && w.entry(0).spot.freqMhz == 14.025, "... holding its frequency");
    check(w.offer(spot("G0JKN", 21.030, "CW"), t0.addSecs(60)) == 0, "a re-spot lands in the same slot");
    check(w.entry(0).spot.freqMhz == 21.030 && w.entry(0).hits == 2, "... replacing the frequency, counting 2");
    check(w.offer(spot("vp8lp", 7.005), t0) == 2, "a lower-case spot still matches the prefix slot");
    check(!w.setCall(0, " g0jkn "), "setting the same call again changes nothing");
    check(w.entry(0).seen, "... and keeps the sighting");
    check(w.setCall(0, "K1ZZ"), "setting a different call reports a change");
    check(!w.entry(0).seen && w.entry(0).hits == 0, "... and drops the old call's sighting");

    check(SpotWatch::ageText(2) == "just now", "age: just now");
    check(SpotWatch::ageText(45) == "45 s ago", "age: seconds");
    check(SpotWatch::ageText(125) == "2 min ago", "age: minutes");
    check(SpotWatch::ageText(7500) == "2 h 05 min ago", "age: hours");
}

void testPanel()
{
    std::printf("-- panel\n");
    SpotWatchPanel p;
    auto* edit1 = p.findChild<QLineEdit*>("wantedCall1");
    auto* info1 = p.findChild<QLabel*>("wantedInfo1");
    auto* note1 = p.findChild<QLabel*>("wantedNote1");
    auto* tune1 = p.findChild<QPushButton*>("wantedTune1");
    auto* tune2 = p.findChild<QPushButton*>("wantedTune2");
    check(edit1 && info1 && note1 && tune1 && tune2, "the row widgets exist");
    if (!(edit1 && info1 && note1 && tune1 && tune2)) return;

    int callsChanged = 0;
    QStringList lastCalls;
    QObject::connect(&p, &SpotWatchPanel::callsChanged, [&](const QStringList& c) {
        ++callsChanged; lastCalls = c;
    });
    int tunes = 0;
    int tunedSlot = -1;
    SpotData tuned;
    QObject::connect(&p, &SpotWatchPanel::tuneRequested, [&](int slot, const SpotData& s) {
        ++tunes; tunedSlot = slot; tuned = s;
    });

    p.setCalls({"G0JKN", "VP8*"});
    check(callsChanged == 0, "setCalls from settings does not report an edit");
    check(edit1->text() == "G0JKN", "the saved call is shown");
    check(!tune1->isEnabled(), "Tune is disabled before any sighting");
    check(!p.isVisible(), "the window starts hidden");

    check(!p.offerSpot(spot("W1AW", 14.025)), "an unwanted spot is refused");
    check(!p.isVisible() && !tune1->isEnabled(), "... and nothing changes on screen");

    check(p.offerSpot(spot("G0JKN/P", 14.0253, "CW")), "a wanted spot is accepted");
    check(p.isVisible(), "... the window shows itself");
    check(p.isFlashing(0), "... the row flashes");
    check(!p.isFlashing(1), "... the other row does not");
    check(tune1->isEnabled() && !tune2->isEnabled(), "... only its Tune button is enabled");
    check(info1->text().contains("14.0253") && info1->text().contains("CW")
              && info1->text().contains("G0JKN/P") && info1->text().contains("K1ABC"),
          "... the row shows the call as spotted, frequency, mode and spotter");
    check(!edit1->styleSheet().isEmpty(), "... the call box is coloured");

    check(p.offerSpot(spot("G0JKN", 21.0301, "CW")), "a re-spot on another band is accepted");
    check(info1->text().contains("21.0301") && !info1->text().contains("14.0253"),
          "... and replaces the held frequency");

    tune1->click();
    check(tunes == 1 && tunedSlot == 0, "Tune emits once, for its own row");
    check(tuned.freqMhz == 21.0301 && tuned.call == "G0JKN", "... carrying the held spot");
    check(!p.isFlashing(0), "... and stops the flash");
    check(!edit1->styleSheet().isEmpty(), "... leaving the steady colour");
    p.setRowNote(0, "Tuned to G0JKN");
    check(note1->text() == "Tuned to G0JKN", "the tune outcome is shown under the row");

    check(p.offerSpot(spot("VP8LP", 7.005), /*announce=*/false), "a quiet re-check records a match");
    check(tune2->isEnabled() && !p.isFlashing(1), "... enabling Tune without flashing");

    edit1->setText("k1zz");
    emit edit1->editingFinished();
    check(callsChanged == 1 && lastCalls.value(0) == "K1ZZ", "editing a call reports the new list, upper-cased");
    check(edit1->text() == "K1ZZ", "... and the box shows it upper-cased");
    check(!tune1->isEnabled() && edit1->styleSheet().isEmpty() && note1->text().isEmpty(),
          "... and the old call's sighting, colour and note are gone");
    emit edit1->editingFinished();
    check(callsChanged == 1, "leaving the box without a change reports nothing");

    // A pattern entry in the window: the ending only.
    edit1->setText("*jtp");
    emit edit1->editingFinished();
    check(info1->text().contains("not spotted yet"), "a usable pattern reads as watching");
    check(!p.offerSpot(spot("W1AW", 14.025)), "... an unrelated spot is refused");
    check(p.offerSpot(spot("CA2JTP", 7.100)), "... a call with that ending is accepted");
    check(info1->text().contains("CA2JTP") && info1->text().contains("7.1000") && p.isFlashing(0),
          "... and the row shows the FULL call that was spotted, and flashes");
    edit1->setText("*p");
    emit edit1->editingFinished();
    check(info1->text().contains("too short"), "a too-short pattern says so on its row");
    check(!p.offerSpot(spot("CA2JTP", 7.100)) && !tune1->isEnabled(),
          "... and matches nothing");

    int beeps = 0;
    QObject::connect(&p, &SpotWatchPanel::beepChanged, [&](bool) { ++beeps; });
    p.setBeepEnabled(true);
    check(p.beepEnabled() && beeps == 0, "setBeepEnabled from settings does not report an edit");
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    testRule();
    testPanel();
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED",
                failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

// maps_log_switch_test — an OPEN Session Map or Grid Map follows the log.
//
// Both maps are windows that stay open beside the logbook. Switching
// operator (File → Switch Operator / Log) re-opens the same LogbookModel on
// a different file. Reported 1 Dec 2026: with the Session Map left open
// across a switch from one log to another, Previous / Next went on walking
// the FIRST log's sessions. The Grid Map had the same fault.
//
// Each dialog is driven exactly as MainWindow drives it: built once on a
// model, then the model is re-opened on another file. Nothing here calls
// refresh() by hand, because nothing in the app did either.

#include "GridMapDialog.h"
#include "LogbookModel.h"
#include "Qso.h"
#include "SessionMapDialog.h"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>

#include <cstdio>

using namespace ShackBook;

namespace {

int failures = 0;

void check(bool cond, const char* what)
{
    std::printf("%s  %s\n", cond ? "PASS" : "FAIL", what);
    if (!cond) ++failures;
}

Qso qso(const char* call, const char* date, const char* time,
        const char* band = "20m", const char* grid = "IO91")
{
    Qso q;
    q.call       = call;
    q.qsoDate    = date;
    q.timeOn     = time;
    q.band       = band;
    q.freq       = 14.074;
    q.mode       = "FT8";
    q.myCall     = "TEST";
    q.gridsquare = grid;
    return q;
}

// Everything the window says, in one string.
QString allText(const QDialog& dlg)
{
    QStringList parts;
    for (const QLabel* l : dlg.findChildren<QLabel*>()) parts << l->text();
    return parts.join(QStringLiteral(" | "));
}

QPushButton* button(const QDialog& dlg, const QString& text)
{
    for (QPushButton* b : dlg.findChildren<QPushButton*>())
        if (b->text() == text) return b;
    return nullptr;
}

// The Grid Map's big "squares worked" figure: the one label that is a number.
QString squaresWorked(const QDialog& dlg)
{
    for (const QLabel* l : dlg.findChildren<QLabel*>()) {
        bool isNumber = false;
        l->text().toInt(&isNumber);
        if (isNumber) return l->text();
    }
    return QStringLiteral("(none)");
}

QComboBox* comboHolding(const QDialog& dlg, const QString& item)
{
    for (QComboBox* c : dlg.findChildren<QComboBox*>())
        if (c->findText(item) >= 0) return c;
    return nullptr;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    if (!tmp.isValid()) { std::printf("FAIL  no temp dir\n"); return 1; }

    const QString logA = tmp.filePath("log-a.sqlite");
    const QString logB = tmp.filePath("log-b-empty.sqlite");
    const QString logC = tmp.filePath("log-c.sqlite");

    LogbookModel model;

    // Log C: one session, 22 Aug 2026. Made first, then left.
    if (!model.open(logC)) { std::printf("FAIL  could not open log C\n"); return 1; }
    Qso c1 = qso("C1AAA", "20260822", "120000", "40m", "FN20");
    check(model.insertQso(c1), "log C takes its QSO");

    // Log B: exists, holds nothing.
    if (!model.open(logB)) { std::printf("FAIL  could not open log B\n"); return 1; }

    // Log A: two sessions, 1 Aug and 5 Aug 2026.
    if (!model.open(logA)) { std::printf("FAIL  could not open log A\n"); return 1; }
    Qso a1 = qso("A1AAA", "20260801", "100000");
    Qso a2 = qso("A2AAA", "20260805", "200000", "20m", "JN58");
    Qso a3 = qso("A3AAA", "20260805", "201000");
    check(model.insertQso(a1) && model.insertQso(a2) && model.insertQso(a3),
          "log A takes its three QSOs");

    SessionMapDialog dlg(&model);
    QPushButton* prev = button(dlg, QStringLiteral("Previous session"));
    QPushButton* next = button(dlg, QStringLiteral("Next session"));
    check(prev && next, "the window has its two buttons");
    if (!prev || !next) return 1;

    std::printf("   log A: %s\n", qPrintable(allText(dlg)));
    check(allText(dlg).contains(QStringLiteral("5 Aug 2026")),
          "on log A the window opens on the latest session, 5 Aug");
    check(prev->isEnabled(), "and there is an earlier session to go back to");

    // ── Switch to the empty log, the way MainWindow does: re-open the model.
    check(model.open(logB), "switch to log B (empty)");
    QApplication::processEvents();
    std::printf("   log B: %s\n", qPrintable(allText(dlg)));
    check(!allText(dlg).contains(QStringLiteral("Aug 2026")),
          "after the switch the window no longer shows log A's session");
    check(allText(dlg).contains(QStringLiteral("No QSOs to show")),
          "an empty log says there are no QSOs");
    check(!prev->isEnabled() && !next->isEnabled(),
          "and Previous / Next have nowhere to go");

    // The reported symptom: Previous still walks log A.
    if (prev->isEnabled()) {
        prev->click();
        QApplication::processEvents();
        std::printf("   log B after Previous: %s\n", qPrintable(allText(dlg)));
    }
    check(!allText(dlg).contains(QStringLiteral("1 Aug 2026")),
          "Previous does not reach back into the log that was left");

    // ── And on to a log with QSOs of its own.
    check(model.open(logC), "switch to log C");
    QApplication::processEvents();
    std::printf("   log C: %s\n", qPrintable(allText(dlg)));
    check(allText(dlg).contains(QStringLiteral("22 Aug 2026")),
          "log C's own session is shown");
    check(!prev->isEnabled(), "with one session there is nothing earlier");

    // -- The Grid Map, through the same three logs --
    std::printf("\n-- Grid Map --\n");
    check(model.open(logA), "back to log A");
    GridMapDialog grid(&model);
    std::printf("   log A: %s squares | %s\n", qPrintable(squaresWorked(grid)), qPrintable(allText(grid)));
    check(squaresWorked(grid) == QStringLiteral("2")
              && allText(grid).contains(QStringLiteral("3 QSOs scanned")),
          "on log A the Grid Map shows its 2 squares from 3 QSOs");

    QComboBox* band = comboHolding(grid, QStringLiteral("20m"));
    check(band != nullptr, "the band filter offers 20m");
    if (!band) return 1;
    band->setCurrentText(QStringLiteral("20m"));
    QApplication::processEvents();
    check(band->currentText() == QStringLiteral("20m") && squaresWorked(grid) == QStringLiteral("2"),
          "filtered to 20m, log A still shows its 2 squares");

    check(model.open(logB), "switch to log B (empty)");
    QApplication::processEvents();
    std::printf("   log B: %s squares | %s\n", qPrintable(squaresWorked(grid)), qPrintable(allText(grid)));
    check(squaresWorked(grid) == QStringLiteral("0")
              && allText(grid).contains(QStringLiteral("0 QSOs scanned")),
          "after the switch the Grid Map shows the empty log, not log A");

    check(model.open(logC), "switch to log C (one 40m QSO)");
    QApplication::processEvents();
    std::printf("   log C: %s squares | %s | band filter '%s'\n", qPrintable(squaresWorked(grid)),
                qPrintable(allText(grid)), qPrintable(band->currentText()));
    check(allText(grid).contains(QStringLiteral("1 QSOs scanned")),
          "log C's one QSO is scanned");
    check(squaresWorked(grid) == QStringLiteral("1"),
          "and its square is shown: the 20m filter chosen on log A is not applied to it");
    check(band->currentText() == QStringLiteral("All"),
          "the band filter is back on All");

    // Straight from a filtered log to one without that band, with no empty
    // log in between to clear the choice on the way.
    check(model.open(logA), "back to log A again");
    QApplication::processEvents();
    band->setCurrentText(QStringLiteral("20m"));
    QApplication::processEvents();
    check(band->currentText() == QStringLiteral("20m"), "20m chosen on log A");
    check(model.open(logC), "switch straight to log C");
    QApplication::processEvents();
    std::printf("   A (20m) -> C: %s squares | band filter '%s'\n",
                qPrintable(squaresWorked(grid)), qPrintable(band->currentText()));
    check(squaresWorked(grid) == QStringLiteral("1"),
          "log C's 40m square is shown, not hidden by log A's 20m filter");
    check(band->currentText() == QStringLiteral("All"),
          "and the band filter reads All");

    model.close();
    std::printf("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED",
                failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

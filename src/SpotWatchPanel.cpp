#include "SpotWatchPanel.h"

#include <QApplication>
#include <QCheckBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

namespace ShackBook {

namespace {

// The two flash colours, and the steady one a sighting settles to. Dark text
// on all three so the call stays readable in either phase and in both the
// light and dark application palettes.
const char* kFlashA = "QLineEdit { background: #ffb000; color: #101010; font-weight: bold; }";
const char* kFlashB = "QLineEdit { background: #00c8ff; color: #101010; font-weight: bold; }";
const char* kHeld   = "QLineEdit { background: #7ddc7d; color: #101010; font-weight: bold; }";

} // namespace

SpotWatchPanel::SpotWatchPanel(QWidget* parent)
    : QDialog(parent)
    , m_rows(SpotWatch::kMaxCalls)
{
    setWindowTitle(QStringLiteral("Wanted Calls"));
    // A tool window: stays above the main window without taking a taskbar
    // entry, and does not block it.
    setWindowFlag(Qt::Tool, true);
    setModal(false);

    auto* outer = new QVBoxLayout(this);

    auto* hint = new QLabel(QStringLiteral(
        "Type up to three callsigns. A spot for one of them flashes here and "
        "stays until a newer one replaces it. G0JKN also matches G0JKN/P. "
        "Use * for the part you did not copy: VP8*, *JTP, *JTP*, CA*TP."));
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("QLabel { color: #6b8099; font-size: 10px; }"));
    outer->addWidget(hint);

    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    for (int i = 0; i < SpotWatch::kMaxCalls; ++i) {
        Row& r = m_rows[i];

        r.edit = new QLineEdit;
        r.edit->setObjectName(QStringLiteral("wantedCall%1").arg(i + 1));
        r.edit->setAccessibleName(QStringLiteral("Wanted call %1").arg(i + 1));
        r.edit->setPlaceholderText(QStringLiteral("Call %1").arg(i + 1));
        r.edit->setMaxLength(16);
        r.edit->setFixedWidth(120);

        r.info = new QLabel(QStringLiteral("-"));
        r.info->setObjectName(QStringLiteral("wantedInfo%1").arg(i + 1));
        r.info->setTextInteractionFlags(Qt::TextSelectableByMouse);

        r.note = new QLabel;
        r.note->setObjectName(QStringLiteral("wantedNote%1").arg(i + 1));
        r.note->setStyleSheet(QStringLiteral("QLabel { color: #6b8099; font-size: 10px; }"));

        r.tune = new QPushButton(QStringLiteral("Tune"));
        r.tune->setObjectName(QStringLiteral("wantedTune%1").arg(i + 1));
        r.tune->setAccessibleName(QStringLiteral("Tune to wanted call %1").arg(i + 1));
        r.tune->setEnabled(false);
        r.tune->setAutoDefault(false);

        auto* text = new QVBoxLayout;
        text->setSpacing(0);
        text->addWidget(r.info);
        text->addWidget(r.note);

        grid->addWidget(r.edit, i, 0);
        grid->addLayout(text,   i, 1);
        grid->addWidget(r.tune, i, 2);

        connect(r.edit, &QLineEdit::editingFinished, this, [this, i] { commitEdit(i); });
        connect(r.tune, &QPushButton::clicked, this, [this, i] {
            const SpotWatch::Entry& e = m_watch.entry(i);
            if (!e.seen) return;
            // Acting on a sighting acknowledges it: stop the flash.
            m_rows[i].flashUntil = QDateTime();
            paintRow(i);
            emit tuneRequested(i, e.spot);
        });
    }
    outer->addLayout(grid);

    m_beep = new QCheckBox(QStringLiteral("Beep when a wanted call is spotted"));
    m_beep->setObjectName(QStringLiteral("wantedBeep"));
    connect(m_beep, &QCheckBox::toggled, this, &SpotWatchPanel::beepChanged);
    outer->addWidget(m_beep);

    m_timer = new QTimer(this);
    m_timer->setInterval(450);
    connect(m_timer, &QTimer::timeout, this, &SpotWatchPanel::onTick);
    m_timer->start();

    resize(430, sizeHint().height());
}

void SpotWatchPanel::setCalls(const QStringList& calls)
{
    m_watch.setCalls(calls);
    for (int i = 0; i < SpotWatch::kMaxCalls; ++i) {
        m_rows[i].edit->setText(m_watch.entry(i).call);
        m_rows[i].flashUntil = QDateTime();
        m_rows[i].note->clear();
        refreshRow(i);
    }
}

bool SpotWatchPanel::beepEnabled() const { return m_beep->isChecked(); }

void SpotWatchPanel::setBeepEnabled(bool on)
{
    const QSignalBlocker block(m_beep);
    m_beep->setChecked(on);
}

void SpotWatchPanel::commitEdit(int slot)
{
    Row& r = m_rows[slot];
    const QString typed = SpotWatch::normalise(r.edit->text());
    if (r.edit->text() != typed) r.edit->setText(typed);
    if (!m_watch.setCall(slot, typed)) return;   // unchanged
    r.flashUntil = QDateTime();
    r.note->clear();
    refreshRow(slot);
    emit callsChanged(m_watch.calls());
}

bool SpotWatchPanel::offerSpot(const SpotData& spot, bool announce)
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const int slot = m_watch.offer(spot, now);
    if (slot < 0) return false;

    Row& r = m_rows[slot];
    r.note->clear();
    if (announce) {
        r.flashUntil = now.addSecs(kFlashSeconds);
        if (!isVisible()) show();
        raise();
        // Flash the taskbar entry too: the operator may be in another
        // program (the radio's own window) when the spot arrives.
        QApplication::alert(parentWidget() ? parentWidget() : this);
        if (m_beep->isChecked()) QApplication::beep();
    }
    refreshRow(slot);
    return true;
}

void SpotWatchPanel::setRowNote(int slot, const QString& note)
{
    if (slot < 0 || slot >= m_rows.size()) return;
    m_rows[slot].note->setText(note);
}

bool SpotWatchPanel::isFlashing(int slot) const
{
    if (slot < 0 || slot >= m_rows.size()) return false;
    const QDateTime& until = m_rows[slot].flashUntil;
    return until.isValid() && QDateTime::currentDateTimeUtc() < until;
}

void SpotWatchPanel::refreshRow(int slot)
{
    Row& r = m_rows[slot];
    const SpotWatch::Entry& e = m_watch.entry(slot);

    if (e.call.isEmpty()) {
        r.info->setText(QStringLiteral("-"));
    } else if (!SpotWatch::isUsable(e.call)) {
        r.info->setText(QStringLiteral("too short - needs %1 characters besides *")
                            .arg(SpotWatch::kMinPatternChars));
    } else if (!e.seen) {
        r.info->setText(QStringLiteral("watching - not spotted yet"));
    } else {
        const qint64 age = e.seenAt.secsTo(QDateTime::currentDateTimeUtc());
        QString text = QStringLiteral("%1  %2 MHz").arg(e.spot.call)
                           .arg(e.spot.freqMhz, 0, 'f', 4);
        if (!e.spot.mode.trimmed().isEmpty())
            text += QStringLiteral("  %1").arg(e.spot.mode.toUpper());
        text += QStringLiteral("  -  %1").arg(SpotWatch::ageText(age));
        if (!e.spot.spotter.isEmpty())
            text += QStringLiteral("  de %1").arg(e.spot.spotter);
        // Past the spot's own lifetime the station may well have moved on.
        // Say so; the row is still tunable, that being the point of holding it.
        if (e.spot.lifetimeSec > 0 && age > e.spot.lifetimeSec)
            text += QStringLiteral("  (old)");
        r.info->setText(text);

        QStringList tip;
        if (!e.spot.source.isEmpty())  tip << QStringLiteral("Source: %1").arg(e.spot.source);
        if (!e.spot.comment.isEmpty()) tip << e.spot.comment;
        if (!e.spot.status.isEmpty())  tip << QStringLiteral("Status: %1").arg(e.spot.status);
        tip << QStringLiteral("Spotted %1 time(s) since this call was entered").arg(e.hits);
        r.info->setToolTip(tip.join(QLatin1Char('\n')));
    }
    if (!e.seen) r.info->setToolTip(QString());
    r.tune->setEnabled(e.seen);
    paintRow(slot);
}

void SpotWatchPanel::paintRow(int slot)
{
    Row& r = m_rows[slot];
    const SpotWatch::Entry& e = m_watch.entry(slot);
    if (!e.seen) {
        r.edit->setStyleSheet(QString());
    } else if (isFlashing(slot)) {
        r.edit->setStyleSheet(QLatin1String(m_phase ? kFlashA : kFlashB));
    } else {
        r.edit->setStyleSheet(QLatin1String(kHeld));
    }
}

void SpotWatchPanel::onTick()
{
    m_phase = !m_phase;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (!m_watch.entry(i).seen) continue;
        // The age text moves on even when nothing else does.
        refreshRow(i);
    }
}

} // namespace ShackBook

#include "PropagationPanel.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace ShackBook {

using Propagation::Rating;

namespace {

// The ratings are chips in AetherSDR's status style: a dark tint of the
// colour behind, the colour itself for the word and a hairline border. The
// foregrounds are AE's own semantic colours (default-dark theme:
// color.accent.success #4dd87a, .warning #ffb84d, .danger #ff4d4d) and the
// amber tint is its color.background.warning. The green and red tints are a
// shade darker than AE's so each word clears 4.5:1 against its chip.
// The word is always shown: the colour is never the only signal.
const char* kChip =
    "QLabel { background: %1; color: %2; border: 1px solid %2; border-radius: 3px;"
    " font-weight: bold; padding: 2px 8px; }";
const char* kGoodBg = "#00452e";
const char* kGoodFg = "#4dd87a";
const char* kFairBg = "#5a3a0a";
const char* kFairFg = "#ffb84d";
const char* kPoorBg = "#3a1010";
const char* kPoorFg = "#ff4d4d";
// An unrated band: no chip, just a muted dash.
const char* kNone  = "QLabel { color: #6b8099; padding: 2px 8px; }";
// ShackBook's own muted label colour and its cyan accent (see main.cpp).
const char* kFaint = "QLabel { color: #6b8099; font-size: 10px; }";
const char* kValue = "QLabel { color: #00d8ef; font-size: 20px; font-weight: bold; }";

QString chip(const char* bg, const char* fg)
{
    return QString::fromLatin1(kChip).arg(QLatin1String(bg), QLatin1String(fg));
}

} // namespace

PropagationPanel::PropagationPanel(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Propagation"));
    // A tool window: stays above the main window without taking a taskbar
    // entry, and does not block it.
    setWindowFlag(Qt::Tool, true);
    setModal(false);

    auto* outer = new QVBoxLayout(this);

    // ── The four figures ──
    auto* figs = new QGridLayout;
    m_sfi  = addFigure(figs, 0, QStringLiteral("Solar flux"), QStringLiteral("propSfi"));
    m_k    = addFigure(figs, 1, QStringLiteral("K"),          QStringLiteral("propK"));
    m_a    = addFigure(figs, 2, QStringLiteral("A (24 h)"),   QStringLiteral("propA"));
    m_xray = addFigure(figs, 3, QStringLiteral("X-ray"),      QStringLiteral("propXray"));
    for (int c = 0; c < 4; ++c) figs->setColumnStretch(c, 1);
    outer->addLayout(figs);

    // ── What they mean ──
    m_explain = new QLabel;
    m_explain->setObjectName(QStringLiteral("propExplain"));
    m_explain->setAccessibleName(QStringLiteral("What the figures mean"));
    m_explain->setWordWrap(true);
    m_explain->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_explain->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    outer->addWidget(m_explain);

    auto* rule = new QFrame;
    rule->setFrameShape(QFrame::HLine);
    rule->setFrameShadow(QFrame::Sunken);
    outer->addWidget(rule);

    // ── Band by band ──
    auto* bands = new QGridLayout;
    bands->setHorizontalSpacing(6);
    bands->setVerticalSpacing(3);
    auto* hBand  = new QLabel(QStringLiteral("Band"));
    auto* hDay   = new QLabel(QStringLiteral("By day"));
    auto* hNight = new QLabel(QStringLiteral("After dark"));
    for (QLabel* h : { hBand, hDay, hNight }) h->setStyleSheet(QLatin1String(kFaint));
    bands->addWidget(hBand,  0, 0);
    bands->addWidget(hDay,   0, 1);
    bands->addWidget(hNight, 0, 2);

    const QVector<Propagation::BandOutlook> blank =
        Propagation::rate(SolarData{}, QDateTime::currentDateTimeUtc());
    m_bandRows.resize(blank.size());
    for (int i = 0; i < blank.size(); ++i) {
        const QString band = blank[i].band;
        auto* name = new QLabel(band);
        BandRow& row = m_bandRows[i];
        row.day = new QLabel;
        row.day->setObjectName(QStringLiteral("propDay_%1").arg(band));
        row.day->setAccessibleName(QStringLiteral("%1 by day").arg(band));
        row.day->setAlignment(Qt::AlignCenter);
        row.night = new QLabel;
        row.night->setObjectName(QStringLiteral("propNight_%1").arg(band));
        row.night->setAccessibleName(QStringLiteral("%1 after dark").arg(band));
        row.night->setAlignment(Qt::AlignCenter);
        bands->addWidget(name,      i + 1, 0);
        bands->addWidget(row.day,   i + 1, 1);
        bands->addWidget(row.night, i + 1, 2);
    }
    bands->setColumnStretch(1, 1);
    bands->setColumnStretch(2, 1);
    outer->addLayout(bands);

    // ── Where it came from, and what it is not ──
    auto* caveat = new QLabel(QStringLiteral(
        "A rule of thumb for each band as a whole, from the figures above. It "
        "is not a forecast for one path: it does not know where the other "
        "station is, the hour, the season or your antenna. Figures from the "
        "NOAA Space Weather Prediction Center."));
    caveat->setObjectName(QStringLiteral("propCaveat"));
    caveat->setWordWrap(true);
    caveat->setStyleSheet(QLatin1String(kFaint));
    outer->addWidget(caveat);

    auto* foot = new QHBoxLayout;
    m_status = new QLabel(QStringLiteral("Not fetched yet."));
    m_status->setObjectName(QStringLiteral("propStatus"));
    m_status->setWordWrap(true);
    m_status->setStyleSheet(QLatin1String(kFaint));
    m_refresh = new QPushButton(QStringLiteral("Refresh"));
    m_refresh->setObjectName(QStringLiteral("propRefresh"));
    m_refresh->setAccessibleName(QStringLiteral("Fetch the figures again"));
    m_refresh->setAutoDefault(false);
    connect(m_refresh, &QPushButton::clicked, this, &PropagationPanel::refreshRequested);
    foot->addWidget(m_status, 1);
    foot->addWidget(m_refresh);
    outer->addLayout(foot);

    setData(SolarData{});
    resize(460, sizeHint().height());
}

PropagationPanel::Figure PropagationPanel::addFigure(QGridLayout* grid, int col,
                                                     const QString& title,
                                                     const QString& objectStem)
{
    Figure f;
    auto* head = new QLabel(title);
    head->setStyleSheet(QLatin1String(kFaint));

    f.value = new QLabel(QStringLiteral("-"));
    f.value->setObjectName(objectStem);
    f.value->setAccessibleName(title);
    f.value->setStyleSheet(QLatin1String(kValue));

    f.word = new QLabel;
    f.word->setObjectName(objectStem + QStringLiteral("Word"));
    f.word->setAccessibleName(QStringLiteral("%1 in a word").arg(title));

    f.when = new QLabel;
    f.when->setObjectName(objectStem + QStringLiteral("When"));
    f.when->setAccessibleName(QStringLiteral("%1 measured").arg(title));
    f.when->setStyleSheet(QLatin1String(kFaint));

    grid->addWidget(head,    0, col);
    grid->addWidget(f.value, 1, col);
    grid->addWidget(f.word,  2, col);
    grid->addWidget(f.when,  3, col);
    return f;
}

void PropagationPanel::paintRating(QLabel* label, Rating r)
{
    label->setText(Propagation::ratingText(r));
    switch (r) {
    case Rating::Good: label->setStyleSheet(chip(kGoodBg, kGoodFg)); break;
    case Rating::Fair: label->setStyleSheet(chip(kFairBg, kFairFg)); break;
    case Rating::Poor: label->setStyleSheet(chip(kPoorBg, kPoorFg)); break;
    default:           label->setStyleSheet(QLatin1String(kNone)); break;
    }
}

// "16:05 UTC" for today's figures, "29 Nov 20:00 UTC" for older ones.
QString PropagationPanel::whenText(const QDateTime& at, const QDateTime& now)
{
    if (!at.isValid()) return {};
    const QDateTime a = at.toUTC();
    if (a.date() == now.toUTC().date())
        return a.toString(QStringLiteral("HH:mm")) + QStringLiteral(" UTC");
    return a.toString(QStringLiteral("d MMM HH:mm")) + QStringLiteral(" UTC");
}

void PropagationPanel::setData(const SolarData& d, const QDateTime& nowUtc)
{
    m_outlook = Propagation::explain(d, nowUtc);
    const Propagation::Outlook& o = m_outlook;

    auto old = [&o](const char* name) {
        return o.stale.contains(QLatin1String(name)) ? QStringLiteral(" (old)") : QString();
    };

    m_sfi.value->setText(d.hasSfi() ? QString::number(d.sfi, 'f', 0) : QStringLiteral("-"));
    m_sfi.word->setText(o.sfiWord);
    m_sfi.when->setText(d.hasSfi() ? whenText(d.sfiAt, nowUtc) + old("Solar flux") : QString());

    m_k.value->setText(d.hasKp() ? QString::number(Propagation::kWhole(d.kp)) : QStringLiteral("-"));
    m_k.value->setToolTip(d.hasKp()
        ? QStringLiteral("Planetary K %1 for the 3 hours from %2")
              .arg(d.kp, 0, 'f', 2).arg(whenText(d.kpAt, nowUtc))
        : QString());
    m_k.word->setText(o.kWord);
    m_k.when->setText(d.hasKp() ? whenText(d.kpAt, nowUtc) + old("K") : QString());

    m_a.value->setText(d.hasA() ? QString::number(d.aIndex) : QStringLiteral("-"));
    m_a.value->setToolTip(QStringLiteral(
        "The mean of the last eight 3-hour a values: the 24 hours up to the latest K period."));
    m_a.word->setText(o.aWord);
    m_a.when->setText(d.hasA() ? whenText(d.kpAt, nowUtc) + old("K") : QString());

    m_xray.value->setText(d.hasXray() ? o.xrayClass : QStringLiteral("-"));
    m_xray.value->setToolTip(d.hasXray()
        ? QStringLiteral("GOES 0.1-0.8 nm flux %1 W/m²").arg(d.xrayWm2, 0, 'e', 2)
        : QString());
    m_xray.word->setText(d.hasXray()
        ? (o.xrayClass.startsWith(QLatin1Char('X')) ? QStringLiteral("major flare")
           : o.xrayClass.startsWith(QLatin1Char('M')) ? QStringLiteral("moderate flare")
           : o.xrayClass.startsWith(QLatin1Char('C')) ? QStringLiteral("small flares")
           : QStringLiteral("quiet"))
        : QString());
    m_xray.when->setText(d.hasXray() ? whenText(d.xrayAt, nowUtc) + old("X-ray") : QString());

    m_explain->setText(o.lines.join(QStringLiteral("\n\n")));

    for (int i = 0; i < m_bandRows.size() && i < o.bands.size(); ++i) {
        paintRating(m_bandRows[i].day,   o.bands[i].day);
        paintRating(m_bandRows[i].night, o.bands[i].night);
    }
}

void PropagationPanel::setFetchError(const QString& errorOrEmpty)
{
    const QString at = QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm"));
    if (errorOrEmpty.isEmpty())
        m_status->setText(QStringLiteral("Fetched %1 UTC.").arg(at));
    else
        m_status->setText(QStringLiteral("Fetch at %1 UTC failed for %2. "
                                         "Showing the last figures received.")
                              .arg(at, errorOrEmpty));
}

void PropagationPanel::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    emit shown();
}

void PropagationPanel::hideEvent(QHideEvent* event)
{
    QDialog::hideEvent(event);
    emit hidden();
}

} // namespace ShackBook

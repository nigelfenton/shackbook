#pragma once
// SpotWatchPanel — the "Wanted Calls" window (Tools → Wanted Calls…).
//
// Up to three callsigns. When any spot source reports one of them the row
// flashes between two colours, the window comes to the front, and the
// sighting stays on the row (with its age) after the spot has scrolled out
// of the cluster window, so it can still be tuned to. The match rule and
// the held state live in SpotWatch.h.
//
// The panel does not own a radio: Tune emits tuneRequested() and the owner
// reports the outcome back with setRowNote().

#include "SpotWatch.h"

#include <QDialog>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;

namespace ShackBook {

class SpotWatchPanel : public QDialog {
    Q_OBJECT
public:
    explicit SpotWatchPanel(QWidget* parent = nullptr);

    // Replace the wanted calls (from saved settings). Does not emit
    // callsChanged().
    void setCalls(const QStringList& calls);
    QStringList calls() const { return m_watch.calls(); }

    bool beepEnabled() const;
    void setBeepEnabled(bool on);

    // Offer a spot from any source. Returns true if it matched a wanted
    // call. `announce` false records the sighting without flashing, raising
    // the window or beeping: used when re-checking spots that were already
    // held when a call was typed in.
    bool offerSpot(const SpotData& spot, bool announce = true);

    // Text under a row's sighting: the outcome of a Tune click.
    void setRowNote(int slot, const QString& note);

    // How long a new sighting flashes before it settles to a steady colour.
    static constexpr int kFlashSeconds = 60;

    // For tests: is this row in its flashing period right now?
    bool isFlashing(int slot) const;
    const SpotWatch& watch() const { return m_watch; }

signals:
    // The operator edited a call. The owner saves the list and re-offers
    // the spots it already holds.
    void callsChanged(const QStringList& calls);
    void beepChanged(bool on);
    // The operator pressed Tune on a row that holds a sighting.
    void tuneRequested(int slot, const ShackBook::SpotData& spot);

private slots:
    void onTick();

private:
    struct Row {
        QLineEdit*   edit{nullptr};
        QLabel*      info{nullptr};
        QLabel*      note{nullptr};
        QPushButton* tune{nullptr};
        QDateTime    flashUntil;   // invalid = not flashing
    };

    void commitEdit(int slot);
    void refreshRow(int slot);
    void paintRow(int slot);

    SpotWatch     m_watch;
    QVector<Row>  m_rows;
    QCheckBox*    m_beep{nullptr};
    QTimer*       m_timer{nullptr};
    bool          m_phase{false};
};

} // namespace ShackBook

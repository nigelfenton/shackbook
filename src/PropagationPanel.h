#pragma once
// PropagationPanel — the "Propagation" window (Tools → Propagation…).
//
// Shows solar flux, K, A and the X-ray level, each with a word for what the
// number means, a few sentences that say what to expect on HF, and a Good /
// Fair / Poor rating for each band from 160 m to 10 m, by day and after
// dark. The rules and the wording live in PropagationExplain.h.
//
// The panel does not fetch anything. Its owner feeds it with setData() and
// listens for shown() / hidden() / refreshRequested() to run the fetch only
// while the window is open.

#include "PropagationExplain.h"

#include <QDateTime>
#include <QDialog>
#include <QVector>

class QGridLayout;
class QLabel;
class QPushButton;

namespace ShackBook {

class PropagationPanel : public QDialog {
    Q_OBJECT
public:
    explicit PropagationPanel(QWidget* parent = nullptr);

    // Show these figures. `nowUtc` is what "old" is measured from; tests
    // pass a fixed instant.
    void setData(const SolarData& data,
                 const QDateTime& nowUtc = QDateTime::currentDateTimeUtc());

    // The outcome of the last fetch: empty for success.
    void setFetchError(const QString& errorOrEmpty);

    // The outlook currently on show (for tests).
    const Propagation::Outlook& outlook() const { return m_outlook; }

signals:
    void shown();
    void hidden();
    void refreshRequested();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct Figure {
        QLabel* value{nullptr};
        QLabel* word{nullptr};
        QLabel* when{nullptr};
    };
    struct BandRow {
        QLabel* day{nullptr};
        QLabel* night{nullptr};
    };

    Figure addFigure(QGridLayout* grid, int col, const QString& title,
                     const QString& objectStem);
    static void paintRating(QLabel* label, Propagation::Rating r);
    static QString whenText(const QDateTime& at, const QDateTime& now);

    Figure m_sfi, m_k, m_a, m_xray;
    QLabel* m_explain{nullptr};
    QVector<BandRow> m_bandRows;
    QLabel* m_status{nullptr};
    QPushButton* m_refresh{nullptr};
    Propagation::Outlook m_outlook;
    bool m_haveFigure{false};         // any figure at all, old or not
};

} // namespace ShackBook

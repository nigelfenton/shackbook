#pragma once
// SpotWatch — a short list of wanted callsigns, matched against every spot.
//
// In a busy contest a spot scrolls out of sight before it can be clicked.
// The operator names up to kMaxCalls stations; when one is spotted the
// sighting is HELD here (frequency, mode, who spotted it, when) until it is
// replaced by a newer sighting or the entry is changed, so it can still be
// tuned to after the spot itself has gone from the cluster window and from
// SpotIndex.
//
// Header-only and free of widgets and sockets so the match rule can be
// tested on its own (tests/spot_watch_test.cpp).
//
// Match rule, in order:
//   • an entry with a '*' is a pattern, each '*' standing for any run of
//     characters (none included), tried against the spot's full call and
//     its base call:  "VP8*" starts with, "*JTP" ends with, "*JTP*"
//     contains, "CA*TP" has a gap. For a call only partly copied.
//     A pattern needs kMinPatternChars real characters besides its stars,
//     or it is unusable and matches nothing: "*A" would take every third
//     spot in a contest and the row would never hold still.
//   • otherwise exact match on the full call, or on the BASE call, so
//     "G0JKN" matches G0JKN/P, G0JKN/QRP and F/G0JKN. The reverse does not
//     hold: an entry of "G0JKN/P" matches only G0JKN/P.
// The first entry that matches wins; entries are compared upper-case.

#include "SpotData.h"

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace ShackBook {

class SpotWatch {
public:
    static constexpr int kMaxCalls = 3;
    static constexpr int kMinPatternChars = 2;

    struct Entry {
        QString   call;        // normalised; empty = slot unused
        bool      seen{false}; // a sighting is held in `spot`
        SpotData  spot;        // the most recent matching spot
        QDateTime seenAt;      // when it matched (UTC)
        int       hits{0};     // matching spots since the entry was set
    };

    SpotWatch() : m_entries(kMaxCalls) {}

    // Upper-case, no surrounding or embedded whitespace.
    static QString normalise(const QString& raw)
    {
        QString s = raw.toUpper();
        s.remove(QLatin1Char(' '));
        s.remove(QLatin1Char('\t'));
        return s.trimmed();
    }

    // The home call inside a portable form: the longest '/'-separated part,
    // the first one on a tie. W1AW/4 → W1AW, F/G0JKN → G0JKN, G0JKN/P →
    // G0JKN. A call without '/' is returned unchanged.
    static QString baseCall(const QString& call)
    {
        const QStringList parts = call.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        QString best;
        for (const QString& p : parts)
            if (p.size() > best.size()) best = p;
        return best.isEmpty() ? call : best;
    }

    static bool isPattern(const QString& wanted)
    {
        return wanted.contains(QLatin1Char('*'));
    }

    // Can this entry ever match? An empty slot cannot, nor can a pattern
    // with too few real characters (see the rule above). The window says so
    // rather than leaving the operator watching a row that will never fire.
    static bool isUsable(const QString& wanted)
    {
        if (wanted.isEmpty()) return false;
        if (!isPattern(wanted)) return true;
        return wanted.size() - wanted.count(QLatin1Char('*')) >= kMinPatternChars;
    }

    // Whole-string match of `text` against `pattern`, where '*' is any run
    // of characters including none. No other character is special.
    static bool globMatch(const QString& pattern, const QString& text)
    {
        qsizetype p = 0, t = 0, star = -1, mark = 0;
        while (t < text.size()) {
            if (p < pattern.size() && pattern[p] == QLatin1Char('*')) {
                star = p++;
                mark = t;
            } else if (p < pattern.size() && pattern[p] == text[t]) {
                ++p;
                ++t;
            } else if (star >= 0) {
                // Let the last star swallow one more character and retry.
                p = star + 1;
                t = ++mark;
            } else {
                return false;
            }
        }
        while (p < pattern.size() && pattern[p] == QLatin1Char('*')) ++p;
        return p == pattern.size();
    }

    // Does one wanted entry match one spotted call? Both already normalised.
    static bool matches(const QString& wanted, const QString& spotted)
    {
        if (spotted.isEmpty() || !isUsable(wanted)) return false;
        if (isPattern(wanted))
            return globMatch(wanted, spotted) || globMatch(wanted, baseCall(spotted));
        return wanted == spotted || wanted == baseCall(spotted);
    }

    // Set one slot. Changing the call drops the held sighting: it belonged
    // to the previous call. Setting the same call again keeps it.
    // Returns true if the slot changed.
    bool setCall(int slot, const QString& raw)
    {
        if (slot < 0 || slot >= kMaxCalls) return false;
        const QString c = normalise(raw);
        if (m_entries[slot].call == c) return false;
        m_entries[slot] = Entry{};
        m_entries[slot].call = c;
        return true;
    }

    // Extra entries beyond kMaxCalls are ignored; missing ones are cleared.
    void setCalls(const QStringList& calls)
    {
        for (int i = 0; i < kMaxCalls; ++i)
            setCall(i, i < calls.size() ? calls[i] : QString());
    }

    QStringList calls() const
    {
        QStringList out;
        for (const Entry& e : m_entries) out << e.call;
        return out;
    }

    const Entry& entry(int slot) const { return m_entries[slot]; }

    // Slot the spot matches, or -1. Does not record anything.
    int slotFor(const QString& spottedCall) const
    {
        const QString s = normalise(spottedCall);
        for (int i = 0; i < kMaxCalls; ++i)
            if (matches(m_entries[i].call, s)) return i;
        return -1;
    }

    // Offer a spot. Returns the slot it was recorded in, or -1 if no entry
    // wants it. `now` is passed in so a test controls the clock.
    int offer(const SpotData& spot, const QDateTime& now)
    {
        const int slot = slotFor(spot.call);
        if (slot < 0) return -1;
        Entry& e = m_entries[slot];
        e.seen   = true;
        e.spot   = spot;
        e.seenAt = now;
        ++e.hits;
        return slot;
    }

    // "just now", "45 s ago", "12 min ago", "2 h 05 min ago".
    static QString ageText(qint64 seconds)
    {
        if (seconds < 5)    return QStringLiteral("just now");
        if (seconds < 60)   return QStringLiteral("%1 s ago").arg(seconds);
        if (seconds < 3600) return QStringLiteral("%1 min ago").arg(seconds / 60);
        return QStringLiteral("%1 h %2 min ago")
            .arg(seconds / 3600)
            .arg((seconds % 3600) / 60, 2, 10, QLatin1Char('0'));
    }

private:
    QVector<Entry> m_entries;
};

} // namespace ShackBook

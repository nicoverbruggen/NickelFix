#pragma once
#include <QHash>
#include <QObject>

namespace nfx {
bool installTapIdle();

// The recognizer knows the interval. Only the delegate deciding to time
// a hold knows when the countdown starts. Both run on the GUI thread.
class TapTimers {
    QHash<QObject *, int> intervals;
public:
    void press(QObject &gesture, int interval) {
        intervals.insert(&gesture, interval);
    }

    int start(QObject &gesture, int id) const {
        if (id) gesture.killTimer(id);
        const int interval = intervals.value(&gesture);
        // Keep Nickel's original cadence for an unknown or invalid interval.
        return gesture.startTimer(interval > 0 ? interval : 100, Qt::PreciseTimer);
    }

    void stop(QObject &gesture, int id) {
        intervals.remove(&gesture);
        if (id) gesture.killTimer(id);
    }
};
}

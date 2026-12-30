#pragma once
#include <QCoreApplication>
#include <QPointer>
#include <QTimer>
#include <QTimerEvent>

namespace nfx {
void setupStandbyTrial();

inline bool standbyModel(const QByteArray &model)
{
    return model == "00000000-0000-0000-0000-000000000390"  // Libra Colour
        || model == "00000000-0000-0000-0000-000000000391"  // Clara BW
        || model == "00000000-0000-0000-0000-000000000393"; // Clara Colour
}

inline int standbyDelay(qint64 age)
{
    // Nickel dates inactivity from the Qt update request, which can
    // precede submission. Allow 100 ms of skew while keeping this
    // delay shorter than the 3 s poll period.
    return age >= 2900 && age < 5800 ? int(5800 - age) : 0;
}

// Delay just this timer event. Nickel still owns the recurring timer and
// performs the full idle, permission and wake-alarm sequence on delivery.
class StandbyTrial : public QObject {
    QPointer<QTimer> poll;
    QTimer pending;
    qint64 (*clockMs)();
    qint64 (*submission)();
    bool (*deep)(const QObject *);
    qint64 stamp = 0;
    int id = -1;
    bool forwarding = false;
public:
    StandbyTrial(QObject *manager, QTimer *source, qint64 (*clock)(),
                 qint64 (*last)(), bool (*isDeep)(const QObject *))
        : QObject(manager), poll(source), clockMs(clock), submission(last), deep(isDeep)
    {
        pending.setTimerType(Qt::PreciseTimer);
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, [this] {
            if (!poll || !poll->isActive() || poll->timerId() != id || deep(parent())
                || submission() != stamp || clockMs() - stamp < 5800) return;
            QTimerEvent event(id);
            QPointer<StandbyTrial> alive(this);
            forwarding = true;
            QCoreApplication::sendEvent(poll.data(), &event);
            if (alive) forwarding = false;
        });
        source->installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (forwarding || watched != poll || event->type() != QEvent::Timer
            || static_cast<QTimerEvent *>(event)->timerId() != poll->timerId()) return false;
        pending.stop();
        stamp = submission();
        if (!stamp || deep(parent())) return false;
        const int delay = standbyDelay(clockMs() - stamp);
        if (!delay) return false;
        id = poll->timerId();
        pending.start(delay);
        return pending.isActive();
    }
};
}

#pragma once
#include "standby_timing.h"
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

inline int standbyDelay(StandbyMode mode, qint64 age, int target = 0)
{
    if (!target) target = mode == StandbyMode::Libra2 ? 3050 : 5800;
    // Only reschedule a Libra 2 poll that cannot pass the idle gate.
    // Leave eligible polls alone, including any listener veto.
    if (mode == StandbyMode::Libra2)
        return age >= 100 && age < 3000 ? int(target - age) : 0;
    // SY7636 starts its day delay after VCOM turns off.
    if (mode == StandbyMode::Elipsa)
        return age >= (target == 5800 ? 3000 : target - 2950) && age < target ? int(target - age) : 0;
    // Nickel dates inactivity from the Qt update request, which can
    // precede submission. Allow 100 ms of skew while keeping this
    // delay shorter than the 3 s poll period.
    return age >= 2900 && age < target ? int(target - age) : 0;
}

// Delay just this timer event. Nickel still owns the recurring timer and
// performs the full idle, permission and wake-alarm sequence on delivery.
class StandbyTrial : public QObject {
    QPointer<QTimer> poll;
    QTimer pending;
    qint64 (*clockMs)();
    StandbyMode mode;
    StandbyTiming timing;
    qint64 (*beginSample)();
    Outcome (*endSample)(qint64);
    void (*changed)(int, int);
    qint64 (*reference)(const QObject *);
    qint64 due = 0;
    bool (*deep)(const QObject *);
    qint64 stamp = 0;
    int id = -1;
    bool forwarding = false;
public:
    StandbyTrial(QObject *manager, QTimer *source, StandbyMode policy, qint64 (*clock)(),
                 qint64 (*last)(const QObject *), bool (*isDeep)(const QObject *),
                 StandbyTiming settings = {}, qint64 (*begin)() = nullptr,
                 Outcome (*end)(qint64) = nullptr, void (*report)(int, int) = nullptr)
        : QObject(manager), poll(source), clockMs(clock), mode(policy), timing(settings),
          beginSample(begin), endSample(end), changed(report), reference(last), deep(isDeep)
    {
        pending.setTimerType(Qt::PreciseTimer);
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, [this] {
            if (!poll || !poll->isActive() || poll->timerId() != id || deep(parent())
                || reference(parent()) != stamp || clockMs() < due) return;
            QTimerEvent event(id);
            QPointer<StandbyTrial> alive(this);
            const bool sample = timing.adaptive && beginSample && endSample && clockMs() - due <= 50;
            const qint64 before = sample ? beginSample() : -1;
            forwarding = true;
            QCoreApplication::sendEvent(poll.data(), &event);
            if (!alive) return;
            forwarding = false;
            if (before < 0 || deep(parent()) || reference(parent()) != stamp) return;
            const int previous = timing.target;
            timing.observe(endSample(before));
            if (changed && timing.target != previous) changed(previous, timing.target);
        });
        source->installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (forwarding || watched != poll || event->type() != QEvent::Timer
            || static_cast<QTimerEvent *>(event)->timerId() != poll->timerId()) return false;
        pending.stop();
        stamp = reference(parent());
        if (!stamp || deep(parent())) return false;
        const qint64 now = clockMs();
        const int delay = standbyDelay(mode, now - stamp, timing.target);
        if (!delay) return false;
        due = now + delay;
        id = poll->timerId();
        pending.start(delay);
        return pending.isActive();
    }
};
}

#pragma once
#include "standby_timing.h"
#include <QCoreApplication>
#include <QPointer>
#include <QTimer>
#include <QTimerEvent>

namespace nfx {
void setupStandbyTiming();

inline StandbyMode standbyMode(const QByteArray &framebuffer, const QByteArray &panel)
{
    if (framebuffer == "hwtcon") return StandbyMode::Hwtcon;
    // Some EPDC boards also have a SY7636. The controller determines
    // whether its ordinary suspend path needs a panel cooldown.
    if (framebuffer == "mxc_epdc_fb") return StandbyMode::Epdc;
    if (framebuffer.isEmpty() && panel == "sy7636") return StandbyMode::Sy7636;
    return StandbyMode::Unsupported;
}

inline int standbyDelay(StandbyMode mode, qint64 age, int target = 0)
{
    if (mode == StandbyMode::Unsupported) return 0;
    if (!target) target = mode == StandbyMode::Epdc ? 3050 : 5800;
    // Only reschedule an EPDC poll that cannot pass the idle gate.
    // Leave eligible polls alone, including any listener veto.
    if (mode == StandbyMode::Epdc)
        return age >= target - 2950 && age >= 100 && age < 3000 ? int(target - age) : 0;
    // SY7636 starts its day delay after VCOM turns off.
    if (mode == StandbyMode::Sy7636)
        return age >= target - 2950 && age < target ? int(target - age) : 0;
    // Nickel dates inactivity from the Qt update request, which can
    // precede submission. Allow 100 ms of skew while keeping this
    // delay shorter than the 3 s poll period.
    return age >= 2900 && age < target ? int(target - age) : 0;
}

// Delay just this timer event. Nickel still owns the recurring timer and
// performs the full idle, permission and wake-alarm sequence on delivery.
class StandbyFilter : public QObject {
    QPointer<QTimer> poll;
    QTimer pending;
    qint64 (*clockMs)();
    StandbyMode mode;
    StandbyTiming timing;
    qint64 (*beginSample)();
    Outcome (*endSample)(qint64);
    void (*changed)(int, int, int);
    qint64 (*reference)(const QObject *);
    qint64 due = 0;
    bool (*deep)(const QObject *);
    qint64 stamp = 0;
    int id = -1;
    bool forwarding = false;

    void disable()
    {
        pending.stop();
        if (poll) poll->removeEventFilter(this);
        if (changed) changed(timing.target, 0, 0);
    }
public:
    StandbyFilter(QObject *manager, QTimer *source, StandbyMode policy, qint64 (*clock)(),
                 qint64 (*last)(const QObject *), bool (*isDeep)(const QObject *),
                 StandbyTiming settings, qint64 (*begin)(),
                 Outcome (*end)(qint64), void (*report)(int, int, int) = nullptr)
        : QObject(manager), poll(source), clockMs(clock), mode(policy), timing(settings),
          beginSample(begin), endSample(end), changed(report), reference(last), deep(isDeep)
    {
        if (!timing.adaptive || !beginSample || !endSample) return;
        pending.setTimerType(Qt::PreciseTimer);
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, [this] {
            if (!poll || !poll->isActive() || poll->timerId() != id || deep(parent())
                || reference(parent()) != stamp || clockMs() < due) return;
            QTimerEvent event(id);
            QPointer<StandbyFilter> alive(this);
            const bool sample = clockMs() - due <= 50;
            const qint64 before = sample ? beginSample() : -1;
            forwarding = true;
            QCoreApplication::sendEvent(poll.data(), &event);
            if (!alive) return;
            forwarding = false;
            if (sample && before < 0) { disable(); return; }
            if (!sample || deep(parent()) || reference(parent()) != stamp) return;
            const int previous = timing.target;
            timing.observe(endSample(before));
            if (!timing.adaptive) { disable(); return; }
            if (changed && timing.target != previous)
                changed(previous, timing.target, timing.sleepsPerStep);
        });
        source->installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (forwarding || watched != poll || event->type() != QEvent::Timer
            || static_cast<QTimerEvent *>(event)->timerId() != poll->timerId()) return false;
        pending.stop();
        if (poll->interval() != 3000 || poll->isSingleShot()
            || poll->timerType() != Qt::VeryCoarseTimer) {
            disable();
            return false;
        }
        stamp = reference(parent());
        if (!stamp || deep(parent())) return false;
        const qint64 now = clockMs();
        const int delay = standbyDelay(mode, now - stamp, timing.target);
        if (!delay) return false;
        due = now + delay;
        id = poll->timerId();
        pending.start(delay);
        if (!pending.isActive()) { disable(); return false; }
        return true;
    }
};
}

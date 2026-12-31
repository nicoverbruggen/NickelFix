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

inline int standbyDelay(StandbyMode mode, qint64 age, int target, int interval,
                        qint64 updateAge)
{
    if (mode == StandbyMode::Unsupported || age < 0 || updateAge < 0) return 0;
    // Leave eligible EPDC polls alone, including any listener veto.
    if (mode == StandbyMode::Epdc && (age < 100 || age >= interval)) return 0;
    if (mode == StandbyMode::Hwtcon && age < interval - 100) return 0;

    // Durations share a unit, but Qt wall time and boot timestamps have
    // different origins. Never compare their absolute values.
    const qint64 wait = qMax(target - age, interval - updateAge);
    const int guard = mode == StandbyMode::Hwtcon ? 20 : 50;
    return wait > 0 && wait <= interval - guard ? int(wait) : 0;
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
    using Reporter = void (*)(StandbyMode, int, const StandbyTiming &);
    Reporter changed;
    qint64 (*reference)(const QObject *);
    qint64 (*update)(const QObject *);
    qint64 (*wallMs)();
    qint64 updateStamp = 0;
    qint64 due = 0;
    bool (*deep)(const QObject *);
    qint64 stamp = 0;
    int id = -1;
    bool forwarding = false;

    bool unchanged() const
    {
        return !deep(parent()) && reference(parent()) == stamp
            && (!update || update(parent()) == updateStamp);
    }

    bool validTimer()
    {
        if (poll->interval() != timing.interval) timing.stop("poll interval changed");
        else if (poll->isSingleShot()) timing.stop("poll became single-shot");
        else if (poll->timerType() != Qt::VeryCoarseTimer) timing.stop("poll timer type changed");
        return timing.adaptive;
    }

    void disable()
    {
        pending.stop();
        if (poll) poll->removeEventFilter(this);
        if (changed) changed(mode, timing.target, timing);
    }
public:
    static constexpr qint64 missingPanelStats = -2;
    static constexpr qint64 missingCursor = -3;

    StandbyFilter(QObject *manager, QTimer *source, StandbyMode policy, qint64 (*clock)(),
                 qint64 (*last)(const QObject *), bool (*isDeep)(const QObject *),
                 StandbyTiming settings, qint64 (*begin)(),
                 Outcome (*end)(qint64), Reporter report = nullptr,
                 qint64 (*qtUpdate)(const QObject *) = nullptr, qint64 (*wall)() = nullptr)
        : QObject(manager), poll(source), clockMs(clock), mode(policy), timing(settings),
          beginSample(begin), endSample(end), changed(report), reference(last), update(qtUpdate), wallMs(wall), deep(isDeep)
    {
        if (!timing.adaptive || !beginSample || !endSample || (update && !wallMs)) return;
        pending.setTimerType(Qt::PreciseTimer);
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, [this] {
            if (!poll || !poll->isActive() || poll->timerId() != id) return;
            if (!validTimer()) { disable(); return; }
            const auto delivered = clockMs();
            if (!unchanged() || delivered < due
                || (update && wallMs() - updateStamp < timing.interval)) return;
            QTimerEvent event(id);
            QPointer<StandbyFilter> alive(this);
            // A later Qt deadline cannot confirm the earlier display target.
            const bool sample = delivered - stamp - timing.target <= 50;
            const qint64 before = sample ? beginSample() : -1;
            forwarding = true;
            QCoreApplication::sendEvent(poll.data(), &event);
            if (!alive) return;
            forwarding = false;
            if (sample && before < 0) {
                timing.stop(before == missingPanelStats ? "suspend stats unavailable before delivery" :
                            before == missingCursor ? "kernel log seek failed" :
                            "sleep clock unavailable before delivery");
                disable();
                return;
            }
            if (!sample || !unchanged()) return;
            const int previous = timing.target;
            const bool wasStable = timing.stable;
            timing.observe(endSample(before));
            if (!timing.adaptive) { disable(); return; }
            if (changed && (timing.target != previous || timing.stable != wasStable))
                changed(mode, previous, timing);
        });
        source->installEventFilter(this);
    }

    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (forwarding || watched != poll || event->type() != QEvent::Timer
            || static_cast<QTimerEvent *>(event)->timerId() != poll->timerId()) return false;
        pending.stop();
        if (!validTimer()) {
            disable();
            return false;
        }
        stamp = reference(parent());
        if (stamp <= 0 || deep(parent())) return false;
        updateStamp = update ? update(parent()) : stamp;
        if (updateStamp <= 0) return false;
        const qint64 now = clockMs();
        const qint64 updateAge = (update ? wallMs() : now) - updateStamp;
        const int delay = standbyDelay(mode, now - stamp, timing.target, timing.interval, updateAge);
        if (!delay) return false;
        due = now + delay;
        id = poll->timerId();
        pending.start(delay);
        if (!pending.isActive()) {
            timing.stop("deferred timer failed to start");
            disable();
            return false;
        }
        return true;
    }
};
}

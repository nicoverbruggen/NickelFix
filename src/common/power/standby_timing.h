#pragma once
#include <QtGlobal>
#include <cstring>
#include <climits>

namespace nfx {
enum class StandbyMode { Unsupported, Hwtcon, Epdc, Sy7636 };
enum class Outcome { Unknown, Slept, XonBlocked, PanelBlocked, ClockUnavailable, PanelStatsUnavailable, KernelLogUnavailable };

// Only accept a driver refusal in the current kernel suspend attempt.
struct SuspendEvidence {
    bool entered = false, blocked = false;
    // Older EPDC kernels need not print suspend entry/exit. Only inspect
    // fresh device errors bracketed by the synchronous timer delivery.
    static Outcome epdc(const char *line)
    {
        const auto device = std::strstr(line, "PM: Device ");
        return device && std::strstr(device, ".epdc failed to suspend: error -")
            ? Outcome::PanelBlocked : Outcome::Unknown;
    }
    Outcome consume(const char *line)
    {
        if (std::strstr(line, "PM: suspend entry")) {
            entered = true;
            blocked = false;
        } else if (entered && (std::strstr(line, "hwtcon_fb_suspend xon off timer pending")
                            || std::strstr(line, "hwtcon_fb_suspend xon on timer pending")
                            || std::strstr(line, "hwtcon_fb_suspend waiting for xon stable"))) {
            blocked = true;
        } else if (entered && std::strstr(line, "PM: suspend exit")) {
            entered = false;
            if (blocked) return Outcome::XonBlocked;
        }
        return Outcome::Unknown;
    }
};

struct PanelStats {
    int failures = -1;
    bool panel = false;
    Outcome compare(const PanelStats &after) const
    {
        return failures >= 0 && after.failures > failures && after.failures - failures == 1
            && after.panel ? Outcome::PanelBlocked : Outcome::Unknown;
    }
};

struct StandbyTiming {
    int interval = 0;
    int target = 0;
    int floor = 0;
    int ceiling = 0;
    int successes = 0;
    int sleepsPerStep = 6;
    int lastBlocked = 0;
    int learnedFloor = 0;
    int inconclusive = 0;
    int refusals = 0;
    bool adaptive = false;
    bool stable = false;
    const char *fallback = nullptr;

    void stop(const char *reason)
    {
        adaptive = false;
        fallback = reason;
    }

    static bool validInterval(qint64 ms)
    {
        // VeryCoarseTimer rounds to whole seconds. Reject mismatched periods
        // and keep two periods plus the refusal step representable.
        return ms > 0 && ms % 1000 == 0 && ms <= (INT_MAX - 150) / 2;
    }

    static StandbyTiming make(int interval, int minimum, int initial)
    {
        StandbyTiming t;
        if (!validInterval(interval)) return t;
        t.interval = interval;
        // Allow 100 ms of Qt/submission skew and 20 ms before the next poll.
        t.ceiling = 2 * interval - 120;
        t.floor = qMax(interval, minimum);
        t.target = qMax(t.floor, initial);
        t.adaptive = t.target <= t.ceiling;
        return t;
    }

    static StandbyTiming epdc(int interval)
    {
        if (!validInterval(interval)) return {};
        return make(interval, interval + 5, interval + 50);
    }

    static StandbyTiming sy7636(int dayUs, int interval)
    {
        if (dayUs <= 0 || dayUs > 5000000) return {};
        const int base = 500 + (dayUs + 999) / 1000;
        return make(interval, base, base + 1200);
    }

    // Day-mode estimates. The reference precedes panel idle.
    static StandbyTiming hwtcon(int powerMs, int xonUs, int interval)
    {
        if (powerMs < 0 || powerMs > 1500 || xonUs <= 0 || xonUs > 5000000) return {};
        const int settled = powerMs + (xonUs + 999) / 1000 + 60;
        return make(interval, settled, settled + 890);
    }

    void observe(Outcome result)
    {
        if (!adaptive) return;
        if (result == Outcome::ClockUnavailable) return stop("sleep clock unavailable after delivery");
        if (result == Outcome::PanelStatsUnavailable) return stop("suspend stats unavailable after delivery");
        if (result == Outcome::KernelLogUnavailable) return stop("kernel log read failed");
        // A veto or an immediate wake is not evidence of a display fault.
        // Stop adjusting polls if we cannot establish sustained sleep.
        if (result == Outcome::Unknown) {
            if (++inconclusive >= 6) stop("six consecutive inconclusive samples");
            return;
        }
        inconclusive = 0;
        if (result == Outcome::XonBlocked || result == Outcome::PanelBlocked) {
            // Only adjust future polls. Never issue an extra suspend request.
            if (target >= ceiling) return stop("display refusal at ceiling");
            if (++refusals >= 3) return stop("three display refusals without sustained sleep");
            // A single outlier only changes the next attempts. Two nearby
            // refusals establish a boundary one step above both failures.
            stable = false;
            if (lastBlocked && qAbs(target - lastBlocked) <= 50) {
                learnedFloor = qMin(ceiling, qMax(target, lastBlocked) + 50);
                sleepsPerStep = qMin(120, sleepsPerStep * 2);
            } else {
                sleepsPerStep = 30;
            }
            lastBlocked = target;
            target = qMin(ceiling, target + 150);
            successes = 0;
            return;
        }
        refusals = 0;
        if (stable || ++successes < sleepsPerStep) return;
        successes = 0;
        const int limit = qMax(floor, learnedFloor);
        if (target == limit) stable = true;
        else target = qMax(limit, target - 50);
    }
};
}

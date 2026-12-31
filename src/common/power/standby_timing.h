#pragma once
#include <QtGlobal>
#include <cstring>

namespace nfx {
enum class StandbyMode { Unsupported, Hwtcon, Epdc, Sy7636 };
enum class Outcome { Unknown, Slept, XonBlocked, PanelBlocked, Unavailable };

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
    int target = 5800;
    int floor = 5800;
    int successes = 0;
    int sleepsPerStep = 6;
    int lastBlocked = 0;
    int inconclusive = 0;
    int refusals = 0;
    static constexpr int ceiling = 5880;
    bool adaptive = false;

    static StandbyTiming epdc()
    {
        StandbyTiming t;
        t.target = 3050;
        t.floor = 3005;
        t.adaptive = true;
        return t;
    }

    static StandbyTiming sy7636(int dayUs)
    {
        StandbyTiming t;
        // Leave at least Nickel's 3 s inactivity window and keep the
        // longest deferral shorter than one native poll period.
        if (dayUs < 1700000 || dayUs > 4100000) return t;
        const int base = 500 + (dayUs + 999) / 1000;
        t.target = base + 1200;
        t.floor = base + 800;
        t.adaptive = true;
        return t;
    }

    // Day-mode estimates. The reference precedes panel idle. Keep a
    // separate allowance for that gap, never fold it into the XON time.
    static StandbyTiming hwtcon(int powerMs, int xonUs)
    {
        StandbyTiming t;
        if (powerMs < 0 || powerMs > 1500 || xonUs <= 0 || xonUs > 5000000) return t;
        const int settled = powerMs + (xonUs + 999) / 1000 + 60;
        if (settled < 4000 || settled + 890 > ceiling) return t;
        t.target = settled + 890;
        t.floor = settled + 400;
        t.adaptive = true;
        return t;
    }

    void observe(Outcome result)
    {
        if (!adaptive) return;
        if (result == Outcome::Unavailable) {
            adaptive = false;
            return;
        }
        // A veto or an immediate wake is not evidence of a display fault.
        // Stop adjusting polls if we cannot establish sustained sleep.
        if (result == Outcome::Unknown) {
            if (++inconclusive >= 6) adaptive = false;
            return;
        }
        inconclusive = 0;
        if (result == Outcome::XonBlocked || result == Outcome::PanelBlocked) {
            // Only adjust future polls. Never issue an extra suspend request.
            if (target >= ceiling || ++refusals >= 3) {
                adaptive = false;
                return;
            }
            // A transient refusal must not raise the driver's minimum.
            // Approach a repeatedly blocked timing more cautiously.
            sleepsPerStep = qAbs(target - lastBlocked) <= 50
                ? qMin(120, sleepsPerStep * 2) : 30;
            lastBlocked = target;
            target = qMin(ceiling, target + 150);
            successes = 0;
            return;
        }
        refusals = 0;
        if (++successes == sleepsPerStep) {
            target = qMax(floor, target - 50);
            successes = 0;
        }
    }
};
}

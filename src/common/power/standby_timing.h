#pragma once
#include <QtGlobal>
#include <cstring>

namespace nfx {
enum class StandbyMode { Hwtcon, Libra2, Elipsa };
enum class Outcome { Unknown, Slept, XonBlocked, PanelBlocked };

// Only accept a driver refusal in the current kernel suspend attempt.
struct SuspendEvidence {
    bool entered = false, blocked = false;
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
    bool adaptive = false;

    static StandbyTiming libra2()
    {
        StandbyTiming t;
        t.target = 3050;
        t.floor = 3005;
        t.adaptive = true;
        return t;
    }

    static StandbyTiming elipsa(int dayUs)
    {
        StandbyTiming t;
        if (dayUs != 2750000) return t;
        const int base = 500 + dayUs / 1000;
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
        if (settled < 4000 || settled + 890 > 5880) return t;
        t.target = settled + 890;
        t.floor = settled + 400;
        t.adaptive = true;
        return t;
    }

    void observe(Outcome result)
    {
        if (!adaptive) return;
        if (result == Outcome::PanelBlocked) {
            // Revert to the original Elipsa trial for this session.
            target = floor = 5800;
            adaptive = false;
        } else if (result == Outcome::XonBlocked) {
            // Keep the deferral below the next native poll even at 2900 ms.
            target = qMin(5880, target + 150);
            floor = target;
            successes = 0;
        } else if (result == Outcome::Slept && ++successes == 6) {
            target = qMax(floor, target - 50);
            successes = 0;
        }
    }
};
}

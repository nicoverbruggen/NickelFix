#include "standby_layout_test.h"
#include "../src/common/power/standby.h"
#include <QEventLoop>
#include <cstdlib>

static qint64 now = 10000, submitted = 0;
static bool deep = false;
static void check(bool passed) { if (!passed) std::abort(); }

static void checkRecovery(nfx::StandbyTiming policy, nfx::Outcome blocked)
{
    using nfx::Outcome;
    const int minimum = policy.floor;
    auto sleep = [&](int count) {
        for (int i = 0; i < count; ++i) policy.observe(Outcome::Slept);
    };
    sleep(180);
    check(policy.target == minimum && policy.stable);
    policy.observe(blocked);
    check(policy.target == minimum + 150 && policy.adaptive && !policy.stable);
    sleep(29);
    policy.observe(Outcome::Unknown);
    check(policy.target == minimum + 150);
    sleep(1);
    check(policy.target == minimum + 100);
    sleep(60);
    check(policy.target == minimum && !policy.stable);
    sleep(30);
    check(policy.stable);
    policy.observe(blocked);
    check(policy.sleepsPerStep == 60 && !policy.stable);
    sleep(179);
    check(policy.target == minimum + 50 && !policy.stable);
    sleep(1);
    check(policy.stable);
    sleep(500);
    check(policy.target == minimum + 50 && policy.adaptive);
    policy.observe(blocked);
    check(!policy.stable && policy.target == minimum + 200 && policy.sleepsPerStep == 120);
    sleep(360);
    check(policy.stable && policy.target == minimum + 100);
    for (int i = 0; i < 6; ++i) policy.observe(Outcome::Unknown);
    check(!policy.adaptive);
}

int main(int argc, char **argv)
{
    using Mode = nfx::StandbyMode;
    checkDiscovery(check);
    const auto Hwtcon = Mode::Hwtcon;
    auto delay = [](Mode mode, int age, int target = 0) {
        if (!target) target = mode == Mode::Epdc ? 3050 : 5800;
        return nfx::standbyDelay(mode, age, target, 3000, age);
    };
    check(delay(Mode::Epdc, 99) == 0);
    check(delay(Mode::Epdc, 100) == 2950);
    check(delay(Mode::Epdc, 2999) == 51);
    check(delay(Mode::Epdc, 3000) == 0);
    check(delay(Mode::Sy7636, 2849) == 0);
    check(delay(Mode::Sy7636, 3000) == 2800);
    check(delay(Mode::Sy7636, 5800) == 0);
    using nfx::Outcome;
    auto libra = nfx::StandbyTiming::epdc(3000);
    auto panel = nfx::StandbyTiming::sy7636(2750000, 3000);
    checkRecovery(libra, Outcome::PanelBlocked);
    checkRecovery(panel, Outcome::PanelBlocked);
    checkRecovery(nfx::StandbyTiming::hwtcon(500, 4350000, 3000), Outcome::XonBlocked);
    auto nearby = panel;
    nearby.observe(Outcome::PanelBlocked);
    for (int i = 0; i < 60; ++i) nearby.observe(Outcome::Slept);
    check(nearby.target == 4500);
    nearby.observe(Outcome::PanelBlocked);
    check(nearby.sleepsPerStep == 60);
    nearby.observe(Outcome::Slept);
    nearby.observe(Outcome::PanelBlocked);
    check(nearby.sleepsPerStep == 30 && nearby.successes == 0);
    nearby.observe(Outcome::KernelLogUnavailable);
    check(!nearby.adaptive && QByteArray(nearby.fallback) == "kernel log read failed");
    check(!nfx::StandbyTiming::sy7636(0, 3000).adaptive);
    check(delay(Mode::Sy7636, 1499, panel.target) == 0);
    check(delay(Mode::Sy7636, 1500, panel.target) == 2950);
    for (int i = 0; i < 6; ++i) {
        libra.observe(Outcome::Slept);
        panel.observe(Outcome::Slept);
    }
    check(libra.target == 3005 && panel.target == 4400);
    check(delay(Mode::Epdc, 2999, libra.target) == 6);
    nfx::PanelStats prior, after;
    prior.failures = 1;
    after.failures = 2;
    check(prior.compare(after) == Outcome::Unknown);
    after.panel = true;
    check(after.compare(after) == Outcome::Unknown);
    for (int i = 0; i < 138; ++i) panel.observe(Outcome::Slept);
    check(panel.target == 3250);
    panel.observe(prior.compare(after));
    check(panel.adaptive && panel.target == 3400 && panel.floor == 3250);
    for (int i = 0; i < 12; ++i) panel.observe(Outcome::Slept);
    check(panel.target == 3400);
    panel.observe(Outcome::PanelBlocked);
    panel.observe(Outcome::Unknown);
    panel.observe(Outcome::PanelBlocked);
    check(panel.adaptive && panel.target == 3700);
    panel.observe(Outcome::PanelBlocked);
    check(!panel.adaptive && QByteArray(panel.fallback) == "three display refusals without sustained sleep");
    check(nfx::SuspendEvidence::epdc("PM: Device 20f4000.epdc failed to suspend: error -16") == Outcome::PanelBlocked);
    check(nfx::SuspendEvidence::epdc("PM: Device 1-0062 failed to suspend: error -16") == Outcome::Unknown);
    check(nfx::SuspendEvidence::epdc("PM: suspend of devices complete") == Outcome::Unknown);
    libra.observe(Outcome::PanelBlocked);
    check(libra.adaptive && libra.target == 3155 && libra.floor == 3005);
    check(delay(Mode::Epdc, 204, libra.target) == 0);
    check(delay(Mode::Epdc, 205, libra.target) == 2950);
    check(delay(Mode::Epdc, 3000, libra.target) == 0);
    auto capped = nfx::StandbyTiming::sy7636(4100000, 3000);
    capped.observe(Outcome::PanelBlocked);
    check(capped.adaptive && capped.target == 5880);
    capped.observe(Outcome::PanelBlocked);
    check(!capped.adaptive && QByteArray(capped.fallback) == "display refusal at ceiling");
    auto timing = nfx::StandbyTiming::hwtcon(500, 4350000, 3000);
    check(timing.adaptive && timing.target == 5800 && timing.floor == 4910);
    auto colour = nfx::StandbyTiming::hwtcon(500, 2750000, 3000);
    check(colour.adaptive && colour.target == 4200 && colour.floor == 3310);
    check(delay(Hwtcon, 2900, colour.target) == 1300);
    checkRecovery(colour, Outcome::XonBlocked);
    using nfx::StandbyTiming;
    const auto shortPanel = StandbyTiming::hwtcon(500, 1500000, 3000);
    check(shortPanel.adaptive && shortPanel.target == 3000 && shortPanel.floor == 3000);
    const auto longer = StandbyTiming::hwtcon(500, 2750000, 4000);
    check(longer.adaptive && longer.target == 4200 && longer.floor == 4000 && longer.ceiling == 7880);
    check(StandbyTiming::epdc(4000).floor == 4005);
    check(StandbyTiming::sy7636(1500000, 4000).floor == 4000);
    check(!StandbyTiming::epdc(0).adaptive && !StandbyTiming::epdc(3500).adaptive);
    check(!StandbyTiming::validInterval(2147484000LL));
    check(!StandbyTiming::hwtcon(500, 2750000, 2000).adaptive);
    check(nfx::standbyDelay(Hwtcon, 4100, 4200, 4000, 3700) == 300);
    check(nfx::standbyDelay(Hwtcon, 4100, 4200, 4000, 3990) == 100);
    check(nfx::standbyDelay(Hwtcon, 4100, 4200, 4000, -1) == 0);
    check(nfx::standbyDelay(Hwtcon, 4100, 4200, 4000, 10) == 0);
    check(nfx::standbyDelay(Mode::Epdc, 3999, 4050, 4000, 3999) == 51);
    check(nfx::StandbyTiming::hwtcon(450, 4350001, 3000).target == 5751);
    check(!nfx::StandbyTiming::hwtcon(-1, 4350000, 3000).adaptive);
    check(!nfx::StandbyTiming::hwtcon(500, 0, 3000).adaptive);
    check(!nfx::StandbyTiming::hwtcon(500, 5000000, 3000).adaptive);
    for (int i = 0; i < 5; ++i) timing.observe(Outcome::Slept);
    timing.observe(Outcome::Unknown);
    check(timing.target == 5800);
    timing.observe(Outcome::Slept);
    check(timing.target == 5750);
    for (int i = 0; i < 120; ++i) timing.observe(Outcome::Slept);
    check(timing.target == 4910);
    timing.observe(Outcome::XonBlocked);
    check(timing.target == 5060);
    for (int i = 0; i < 12; ++i) timing.observe(Outcome::Slept);
    check(timing.target == 5060);
    for (int i = 0; i < 6; ++i) {
        timing.observe(Outcome::XonBlocked);
        timing.observe(Outcome::Slept);
    }
    check(timing.adaptive && timing.target == 5880);
    timing.observe(Outcome::XonBlocked);
    check(delay(Hwtcon, 2900, timing.target) == 2980);
    nfx::SuspendEvidence evidence;
    evidence.consume("hwtcon_fb_suspend xon off timer pending");
    evidence.consume("PM: suspend entry");
    evidence.consume("battery failed");
    check(evidence.consume("PM: suspend exit") == Outcome::Unknown);
    evidence.consume("PM: suspend entry");
    evidence.consume("hwtcon_fb_suspend waiting for xon stable");
    check(evidence.consume("PM: suspend exit") == Outcome::XonBlocked);
    QCoreApplication app(argc, argv);
    check(nfx::standbyMode("hwtcon", {}) == Hwtcon);
    check(nfx::standbyMode("mxc_epdc_fb", "sy7636") == Mode::Epdc);
    check(nfx::standbyMode({}, "sy7636") == Mode::Sy7636);
    check(nfx::standbyMode("other", "sy7636") == Mode::Unsupported);
    check(nfx::standbyMode({}, {}) == Mode::Unsupported);
    check(delay(Mode::Unsupported, 3100) == 0);
    auto ambiguous = nfx::StandbyTiming::epdc(3000);
    for (int i = 0; i < 5; ++i) ambiguous.observe(Outcome::Unknown);
    check(ambiguous.adaptive);
    ambiguous.observe(Outcome::Slept);
    for (int i = 0; i < 6; ++i) ambiguous.observe(Outcome::Unknown);
    check(!ambiguous.adaptive && QByteArray(ambiguous.fallback) == "six consecutive inconclusive samples");
    check(!timing.adaptive);
    check(nfx::StandbyTiming::sy7636(1699999, 3000).adaptive);
    check(!nfx::StandbyTiming::sy7636(4180001, 3000).adaptive);
    check(nfx::StandbyTiming::sy7636(2500000, 3000).target == 4200);
    QObject manager;
    {
        static qint64 wall = 1000000, qtStamp = 0;
        static int samples = 0;
        QTimer source;
        source.setTimerType(Qt::VeryCoarseTimer);
        source.start(4000);
        int delivered = 0;
        QObject::connect(&source, &QTimer::timeout, [&] { ++delivered; });
        nfx::StandbyFilter filter(&manager, &source, Hwtcon, [] { return now; },
            [](const QObject *) { return submitted; }, [](const QObject *) { return deep; },
            nfx::StandbyTiming::hwtcon(500, 2750000, 4000), []() -> qint64 { ++samples; return 0; },
            [](qint64) { return Outcome::Slept; }, nullptr,
            [](const QObject *) { return qtStamp; }, [] { return wall; });
        auto attempt = [&](int age, int elapsed, bool redraw) {
            submitted = now - 4180;
            qtStamp = wall - age;
            QTimerEvent event(source.timerId());
            QCoreApplication::sendEvent(&source, &event);
            if (redraw) ++qtStamp;
            now += elapsed;
            wall += elapsed;
            QEventLoop wait;
            QTimer::singleShot(elapsed + 60, &wait, &QEventLoop::quit);
            wait.exec();
        };
        attempt(3900, 100, false);
        check(delivered == 1 && samples == 0);
        attempt(4050, 20, true);
        check(delivered == 1 && samples == 0);
        attempt(4050, 20, false);
        check(delivered == 2 && samples == 1);
        submitted = 0;
    }
    QTimer poll;
    poll.setTimerType(Qt::VeryCoarseTimer);
    poll.start(3000);
    int calls = 0;
    QObject::connect(&poll, &QTimer::timeout, [&] { ++calls; });
    nfx::StandbyFilter filter(&manager, &poll, nfx::StandbyMode::Hwtcon, [] { return now; },
        [](const QObject *) { return submitted; }, [](const QObject *) { return deep; },
        nfx::StandbyTiming::hwtcon(500, 4350000, 3000), []() -> qint64 { return 0; },
        [](qint64) { return Outcome::Slept; });
    auto tick = [&] {
        QTimerEvent event(poll.timerId());
        QCoreApplication::sendEvent(&poll, &event);
    };
    auto settle = [&] {
        now += 100;
        QEventLoop loop;
        QTimer::singleShot(100, &loop, &QEventLoop::quit);
        loop.exec();
    };
    check(delay(Hwtcon, 2899) == 0 && delay(Hwtcon, 2900) == 2900);
    check(delay(Hwtcon, 3086) == 2714 && delay(Hwtcon, 3233) == 2567);
    check(delay(Hwtcon, 4000) == 1800 && delay(Hwtcon, 5799) == 1);
    check(delay(Hwtcon, 4762) == 1038 && delay(Hwtcon, 5800) == 0);
    tick();
    submitted = now - 5853;
    tick();
    check(calls == 2);
    submitted = now - 5780;
    tick();
    check(calls == 2);
    settle();
    check(calls == 3 && poll.isActive() && poll.interval() == 3000);
    submitted = now - 5780;
    tick();
    submitted = now;
    settle();
    check(calls == 3);
    submitted = now - 5780;
    tick();
    deep = true;
    settle();
    check(calls == 3);
    submitted = now - 5780;
    tick();
    check(calls == 4);
    deep = false;
    tick();
    poll.stop();
    settle();
    check(calls == 4);

    {
        QTimer displayPoll;
        displayPoll.setTimerType(Qt::VeryCoarseTimer);
        displayPoll.start(3000);
        static int revised = 0;
        nfx::StandbyFilter adaptive(&manager, &displayPoll, Hwtcon, [] { return now; },
            [](const QObject *) { return submitted; }, [](const QObject *) { return deep; },
            nfx::StandbyTiming::hwtcon(500, 4350000, 3000), []() -> qint64 { return 0; },
            [](qint64) { return Outcome::XonBlocked; }, [](Mode, int, const StandbyTiming &state) {
                check(!state.fallback && state.sleepsPerStep == 30);
                revised = state.target;
            });
        submitted = now - 5780;
        QTimerEvent event(displayPoll.timerId());
        QCoreApplication::sendEvent(&displayPoll, &event);
        now += 20;
        QEventLoop wait;
        QTimer::singleShot(100, &wait, &QEventLoop::quit);
        wait.exec();
        check(revised == 5880);
    }

    {
        QTimer source;
        source.setTimerType(Qt::VeryCoarseTimer);
        source.start(3000);
        int delivered = 0;
        QObject::connect(&source, &QTimer::timeout, [&] { ++delivered; });
        nfx::StandbyFilter filter(&manager, &source, Hwtcon, [] { return now; },
            [](const QObject *) { return submitted; }, [](const QObject *) { return deep; },
            nfx::StandbyTiming::hwtcon(500, 4350000, 3000), []() -> qint64 { return -1; },
            [](qint64) { std::abort(); return Outcome::Unknown; },
            [](Mode mode, int target, const StandbyTiming &state) {
                check(mode == Mode::Hwtcon && target == 5800 && state.ceiling == 5880);
                check(QByteArray(state.fallback) == "sleep clock unavailable before delivery");
            });
        submitted = now - 5780;
        QTimerEvent event(source.timerId());
        QCoreApplication::sendEvent(&source, &event);
        check(delivered == 0);
        now += 20;
        QEventLoop wait;
        QTimer::singleShot(100, &wait, &QEventLoop::quit);
        wait.exec();
        check(delivered == 1);
        submitted = now - 5780;
        QCoreApplication::sendEvent(&source, &event);
        check(delivered == 2);
    }

    // Reproduce an eligible first poll just past Nickel's 3 s gate.
    poll.start(3000);
    submitted = now - 3086;
    tick();
    check(calls == 4);
    now += 2714;
    QEventLoop loop;
    QObject::connect(&poll, &QTimer::timeout, &loop, &QEventLoop::quit);
    QTimer::singleShot(2950, &loop, &QEventLoop::quit);
    loop.exec();
    check(calls == 5 && poll.isActive());
}

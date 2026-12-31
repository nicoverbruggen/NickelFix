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
    sleep(120);
    check(policy.target == minimum);
    for (int threshold : {30, 60, 120, 120}) {
        policy.observe(blocked);
        check(policy.target == minimum + 150 && policy.adaptive);
        sleep(threshold - 1);
        policy.observe(Outcome::Unknown);
        check(policy.target == minimum + 150);
        sleep(1);
        check(policy.target == minimum + 100);
        sleep(2 * threshold);
        check(policy.target == minimum);
    }
    sleep(240);
    check(policy.target == minimum && policy.adaptive);
}

int main(int argc, char **argv)
{
    using Mode = nfx::StandbyMode;
    checkDiscovery(check);
    const auto Hwtcon = Mode::Hwtcon;
    check(nfx::standbyDelay(Mode::Epdc, 99) == 0);
    check(nfx::standbyDelay(Mode::Epdc, 100) == 2950);
    check(nfx::standbyDelay(Mode::Epdc, 2999) == 51);
    check(nfx::standbyDelay(Mode::Epdc, 3000) == 0);
    check(nfx::standbyDelay(Mode::Sy7636, 2849) == 0);
    check(nfx::standbyDelay(Mode::Sy7636, 3000) == 2800);
    check(nfx::standbyDelay(Mode::Sy7636, 5800) == 0);
    using nfx::Outcome;
    auto libra = nfx::StandbyTiming::epdc();
    auto panel = nfx::StandbyTiming::sy7636(2750000);
    checkRecovery(libra, Outcome::PanelBlocked);
    checkRecovery(panel, Outcome::PanelBlocked);
    checkRecovery(nfx::StandbyTiming::hwtcon(500, 4350000), Outcome::XonBlocked);
    auto nearby = panel;
    nearby.observe(Outcome::PanelBlocked);
    for (int i = 0; i < 60; ++i) nearby.observe(Outcome::Slept);
    check(nearby.target == 4500);
    nearby.observe(Outcome::PanelBlocked);
    check(nearby.sleepsPerStep == 60);
    nearby.observe(Outcome::Slept);
    nearby.observe(Outcome::PanelBlocked);
    check(nearby.sleepsPerStep == 30 && nearby.successes == 0);
    nearby.observe(Outcome::Unavailable);
    check(!nearby.adaptive);
    check(!nfx::StandbyTiming::sy7636(0).adaptive);
    check(nfx::standbyDelay(Mode::Sy7636, 1499, panel.target) == 0);
    check(nfx::standbyDelay(Mode::Sy7636, 1500, panel.target) == 2950);
    for (int i = 0; i < 6; ++i) {
        libra.observe(Outcome::Slept);
        panel.observe(Outcome::Slept);
    }
    check(libra.target == 3005 && panel.target == 4400);
    check(nfx::standbyDelay(Mode::Epdc, 2999, libra.target) == 6);
    nfx::PanelStats prior, after;
    prior.failures = 1;
    after.failures = 2;
    check(prior.compare(after) == Outcome::Unknown);
    after.panel = true;
    check(after.compare(after) == Outcome::Unknown);
    for (int i = 0; i < 42; ++i) panel.observe(Outcome::Slept);
    check(panel.target == 4050);
    panel.observe(prior.compare(after));
    check(panel.adaptive && panel.target == 4200 && panel.floor == 4050);
    for (int i = 0; i < 12; ++i) panel.observe(Outcome::Slept);
    check(panel.target == 4200);
    panel.observe(Outcome::PanelBlocked);
    panel.observe(Outcome::Unknown);
    panel.observe(Outcome::PanelBlocked);
    check(panel.adaptive && panel.target == 4500);
    panel.observe(Outcome::PanelBlocked);
    check(!panel.adaptive);
    check(nfx::SuspendEvidence::epdc("PM: Device 20f4000.epdc failed to suspend: error -16") == Outcome::PanelBlocked);
    check(nfx::SuspendEvidence::epdc("PM: Device 1-0062 failed to suspend: error -16") == Outcome::Unknown);
    check(nfx::SuspendEvidence::epdc("PM: suspend of devices complete") == Outcome::Unknown);
    libra.observe(Outcome::PanelBlocked);
    check(libra.adaptive && libra.target == 3155 && libra.floor == 3005);
    check(nfx::standbyDelay(Mode::Epdc, 204, libra.target) == 0);
    check(nfx::standbyDelay(Mode::Epdc, 205, libra.target) == 2950);
    check(nfx::standbyDelay(Mode::Epdc, 3000, libra.target) == 0);
    auto capped = nfx::StandbyTiming::sy7636(4100000);
    capped.observe(Outcome::PanelBlocked);
    check(capped.adaptive && capped.target == 5880);
    capped.observe(Outcome::PanelBlocked);
    check(!capped.adaptive);
    auto timing = nfx::StandbyTiming::hwtcon(500, 4350000);
    check(timing.adaptive && timing.target == 5800 && timing.floor == 5310);
    check(nfx::StandbyTiming::hwtcon(450, 4350001).target == 5751);
    check(!nfx::StandbyTiming::hwtcon(-1, 4350000).adaptive);
    check(!nfx::StandbyTiming::hwtcon(500, 0).adaptive);
    check(!nfx::StandbyTiming::hwtcon(500, 5000000).adaptive);
    for (int i = 0; i < 5; ++i) timing.observe(Outcome::Slept);
    timing.observe(Outcome::Unknown);
    check(timing.target == 5800);
    timing.observe(Outcome::Slept);
    check(timing.target == 5750);
    for (int i = 0; i < 90; ++i) timing.observe(Outcome::Slept);
    check(timing.target == 5310);
    timing.observe(Outcome::XonBlocked);
    check(timing.target == 5460);
    for (int i = 0; i < 12; ++i) timing.observe(Outcome::Slept);
    check(timing.target == 5460);
    for (int i = 0; i < 3; ++i) {
        timing.observe(Outcome::XonBlocked);
        timing.observe(Outcome::Slept);
    }
    check(timing.adaptive && timing.target == 5880);
    timing.observe(Outcome::XonBlocked);
    check(nfx::standbyDelay(Hwtcon, 2900, timing.target) == 2980);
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
    check(nfx::standbyDelay(Mode::Unsupported, 3100) == 0);
    auto ambiguous = nfx::StandbyTiming::epdc();
    for (int i = 0; i < 5; ++i) ambiguous.observe(Outcome::Unknown);
    check(ambiguous.adaptive);
    ambiguous.observe(Outcome::Slept);
    for (int i = 0; i < 6; ++i) ambiguous.observe(Outcome::Unknown);
    check(!ambiguous.adaptive);
    check(!timing.adaptive);
    check(!nfx::StandbyTiming::sy7636(1699999).adaptive);
    check(!nfx::StandbyTiming::sy7636(4100001).adaptive);
    check(nfx::StandbyTiming::sy7636(2500000).target == 4200);
    QObject manager;
    QTimer poll;
    poll.setTimerType(Qt::VeryCoarseTimer);
    poll.start(3000);
    int calls = 0;
    QObject::connect(&poll, &QTimer::timeout, [&] { ++calls; });
    nfx::StandbyFilter filter(&manager, &poll, nfx::StandbyMode::Hwtcon, [] { return now; },
        [](const QObject *) { return submitted; }, [](const QObject *) { return deep; },
        nfx::StandbyTiming::hwtcon(500, 4350000), []() -> qint64 { return 0; },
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
    check(nfx::standbyDelay(Hwtcon, 2899) == 0 && nfx::standbyDelay(Hwtcon, 2900) == 2900);
    check(nfx::standbyDelay(Hwtcon, 3086) == 2714 && nfx::standbyDelay(Hwtcon, 3233) == 2567);
    check(nfx::standbyDelay(Hwtcon, 4000) == 1800 && nfx::standbyDelay(Hwtcon, 5799) == 1);
    check(nfx::standbyDelay(Hwtcon, 4762) == 1038 && nfx::standbyDelay(Hwtcon, 5800) == 0);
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
            nfx::StandbyTiming::hwtcon(500, 4350000), []() -> qint64 { return 0; },
            [](qint64) { return Outcome::XonBlocked; }, [](int, int target, int sleeps) {
                check(sleeps == 30);
                revised = target;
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
            nfx::StandbyTiming::hwtcon(500, 4350000), []() -> qint64 { return -1; },
            [](qint64) { std::abort(); return Outcome::Unknown; });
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

#include "../src/common/power/standby.h"
#include <QEventLoop>
#include <cstdlib>

static qint64 now = 10000, submitted = 0;
static bool deep = false;
static void check(bool passed) { if (!passed) std::abort(); }

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    check(nfx::standbyModel("00000000-0000-0000-0000-000000000390"));
    check(nfx::standbyModel("00000000-0000-0000-0000-000000000391"));
    check(nfx::standbyModel("00000000-0000-0000-0000-000000000393"));
    check(!nfx::standbyModel("00000000-0000-0000-0000-000000000392"));
    check(!nfx::standbyModel("390"));
    check(!nfx::standbyModel({}));
    QObject manager;
    QTimer poll;
    poll.start(3000);
    int calls = 0;
    QObject::connect(&poll, &QTimer::timeout, [&] { ++calls; });
    nfx::StandbyTrial filter(&manager, &poll, [] { return now; },
        [] { return submitted; }, [](const QObject *) { return deep; });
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
    check(nfx::standbyDelay(2899) == 0 && nfx::standbyDelay(2900) == 2900);
    check(nfx::standbyDelay(3086) == 2714 && nfx::standbyDelay(3233) == 2567);
    check(nfx::standbyDelay(4000) == 1800 && nfx::standbyDelay(5799) == 1);
    check(nfx::standbyDelay(4762) == 1038 && nfx::standbyDelay(5800) == 0);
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

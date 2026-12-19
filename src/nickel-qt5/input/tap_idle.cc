#include "tap_idle.h"
#include "../kepub-reader/detour.h"
#include "signatures.h"
#include <QGestureRecognizer>
#include <QTouchEvent>
#include <dlfcn.h>

extern "C" void *nh_dlhook(void *, const char *, void *);

namespace nfx {
namespace {
using Result = QGestureRecognizer::Result;
using Touch = Result (*)(void *, QObject *, QObject *, QTouchEvent *);
using Clock = void (*)(QObject *);
Touch nativeTouch;
Clock nativeStart, nativeStop;
bool (*isPressed)(const QObject *);
TapTimers timers;

// The checked timer-event handler reads the threshold from the recognizer.
// Separately, the constructor and destructor own a timer ID in the gesture.
int threshold(const void *recognizer)
{
    int ms;
    std::memcpy(&ms, static_cast<const unsigned char *>(recognizer) + 44, sizeof ms);
    return ms;
}

int timerId(QObject *gesture)
{
    int id;
    std::memcpy(&id, reinterpret_cast<unsigned char *>(gesture) + 44, sizeof id);
    return id;
}

void setTimerId(QObject *gesture, int id)
{
    std::memcpy(reinterpret_cast<unsigned char *>(gesture) + 44, &id, sizeof id);
}

void disarm(QObject *gesture)
{
    timers.stop(*gesture, timerId(gesture));
    setTimerId(gesture, 0);
}

Result recognizeTouch(void *recognizer, QObject *gesture, QObject *widget, QTouchEvent *event)
{
    const auto result = nativeTouch(recognizer, gesture, widget, event);
    // Nickel forwards TouchCancel but ignores it in the touch overload.
    // Ask Qt to reset the active press before its pending check can fire.
    if (event->type() == QEvent::TouchCancel && result == QGestureRecognizer::Ignore
        && isPressed(gesture))
        return QGestureRecognizer::CancelGesture;
    if (event->type() == QEvent::TouchBegin && isPressed(gesture))
        timers.press(*gesture, threshold(recognizer));
    // On the first release of a possible double tap Nickel clears the
    // pressed flag without stopping the stopwatch. Only the widget should
    // still have a timer while it waits for the second tap.
    if (event->type() == QEvent::TouchEnd && !isPressed(gesture))
        disarm(gesture);
    return result;
}

void start(QObject *gesture)
{
    nativeStart(gesture);
    if (isPressed(gesture))
        setTimerId(gesture, timers.start(*gesture, timerId(gesture)));
}

// Creation, reset, ordinary release, recognition and destruction stop the
// stopwatch. Nickel still checks the elapsed time and sets the held flag.
// The widget owns a separate double-tap timer. Never cancel it here.
void stop(QObject *gesture)
{
    nativeStop(gesture);
    disarm(gesture);
}

struct Hook { const char *name; void *replacement; void *original; };

bool compatible(const ModuleMemory &memory, const Hook *installed, size_t count)
{
    const auto resolve = [=](const char *name) {
        for (size_t i = 0; i < count; ++i)
            if (!std::strcmp(installed[i].name, name))
                return reinterpret_cast<uintptr_t>(installed[i].replacement);
        return reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, name));
    };
    for (const auto &method : tapCode::methods) {
        const auto entry = reinterpret_cast<uintptr_t>(dlsym(RTLD_DEFAULT, method.symbol));
        if (!(entry & 1) || !matchesCode(memory, entry - 1, method.code, resolve))
            return false;
    }
    // A delegate that accepts a hold starts the stopwatch through this
    // import. A direct call would bypass us and lose stationary holds.
    const auto receiver = resolve("_ZN15GestureReceiver21sendGestureToDelegateEP13QGestureEventP15GestureDelegate");
    return (receiver & 1) && memory.contains(receiver - 1, 0x188, Read | Execute)
        && callsSymbol(memory, receiver - 1 + 0x184, resolve("_ZN10TapGesture19startLongPressTimerEv"));
}
}

bool installTapIdle()
{
    const auto memory = ModuleMemory::containing(dlsym(RTLD_DEFAULT, "_ZN10TapGestureC1EP7QObject"));
    if (!compatible(memory, nullptr, 0)) return false;
    void *lib = dlopen("libnickel.so.1.0.0", RTLD_NOW | RTLD_NOLOAD);
    if (!lib) return false;
    Hook hooks[] = {
        {"_ZN20TapGestureRecognizer9recognizeEP10TapGestureP7QObjectP11QTouchEvent", reinterpret_cast<void *>(recognizeTouch)},
        {"_ZN10TapGesture19startLongPressTimerEv", reinterpret_cast<void *>(start)},
        {"_ZN10TapGesture18stopLongPressTimerEv", reinterpret_cast<void *>(stop)}
    };
    for (auto &hook : hooks) hook.original = dlsym(RTLD_DEFAULT, hook.name);
    nativeTouch = reinterpret_cast<Touch>(hooks[0].original);
    nativeStart = reinterpret_cast<Clock>(hooks[1].original);
    nativeStop = reinterpret_cast<Clock>(hooks[2].original);
    isPressed = reinterpret_cast<decltype(isPressed)>(dlsym(RTLD_DEFAULT, "_ZNK10TapGesture9isPressedEv"));

    size_t installed = 0;
    bool conflict = false;
    for (auto &hook : hooks) {
        void *prior = nh_dlhook(lib, hook.name, hook.replacement);
        if (!prior) break;
        ++installed;
        if (prior != hook.original) {
            hook.original = prior;
            conflict = true;
            break;
        }
    }
    const bool active = !conflict && installed == tapCode::count(hooks)
        && compatible(memory, hooks, installed);
    if (!active) {
        while (installed) {
            const auto &hook = hooks[--installed];
            if (nh_dlhook(lib, hook.name, hook.original) != hook.replacement)
                ntf_patch_unsafe("Cannot restore tap gesture import");
        }
    }
    dlclose(lib);
    return active;
}
}

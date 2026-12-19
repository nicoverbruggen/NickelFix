#pragma once
#include "../../common/compat/code_signature.h"

namespace nfx {
namespace tapCode {
// Check timer ownership, gesture state and event handling at their own
// entry points. Device-specific distance thresholds and Qt meta-object
// code can move or change independently of the timer.
template<typename T, size_t N> constexpr size_t count(const T (&)[N]) { return N; }

static constexpr CodeReference constructCalls[] = {
    {8, "_ZN8QGestureC2EP7QObject"},
    {18, "_ZN12GestureMixinC2Ev"},
    {42, "_ZN7QObject10startTimerEiN2Qt9TimerTypeE"},
    {78, "_ZN8QGestureD2Ev"},
    {82, "__cxa_end_cleanup"},
    {120, "_ZdlPv"},
};
static constexpr CodeReference constructData[] = {
    {132, "_ZTV10TapGesture"},
};
static constexpr CodeReference startLongPressTimerCalls[] = {
    {12, "_ZN13QElapsedTimer5startEv", Branch::Tail},
};
static constexpr CodeReference stopLongPressTimerCalls[] = {
    {12, "_ZN13QElapsedTimer10invalidateEv", Branch::Tail},
};
static constexpr CodeReference longPressTimerCalls[] = {
    {10, "_ZNK13QElapsedTimer7isValidEv"},
    {30, "_ZNK13QElapsedTimer7elapsedEv", Branch::Tail},
};
static constexpr CodeReference stopTimersCalls[] = {
    {10, "_ZN10TapGesture18stopLongPressTimerEv", Branch::Tail},
};
static constexpr CodeReference destroyCalls[] = {
    {18, "_ZN10TapGesture10stopTimersEv"},
    {26, "_ZN7QObject9killTimerEi"},
    {58, "_ZdlPv"},
    {64, "_ZN8QGestureD2Ev"},
};
static constexpr CodeReference destroyData[] = {
    {76, "_ZTV10TapGesture"},
};
static constexpr CodeReference disposeCalls[] = {
    {6, "_ZN10TapGestureD1Ev"},
    {12, "_ZdlPv"},
};
static constexpr CodeReference recognizeTimerCalls[] = {
    {16, "_ZNK8QGesture5stateEv"},
    {26, "_ZNK8QGesture5stateEv"},
    {46, "_ZNK10TapGesture14allowDoubleTapEv"},
    {54, "_ZNK10TapGesture9isPressedEv"},
    {86, "_ZNK10TapGesture9isPressedEv"},
    {102, "_ZNK10TapGesture16doubleTapTimerIDEv"},
    {112, "_ZNK10TapGesture16doubleTapTimerIDEv"},
    {120, "_ZN7QObject9killTimerEi"},
    {128, "_ZN10TapGesture19setDoubleTapTimerIDEi"},
    {140, "_ZNK10TapGesture21longPressTimerElapsedEv"},
    {160, "_ZN10TapGesture18stopLongPressTimerEv"},
    {168, "_ZN10TapGesture7setHeldEb"},
};
static constexpr CodeReference recognizeTouchCalls[] = {
    {18, "_ZNK8QGesture5stateEv"},
    {40, "_ZNK12QTouchDevice4typeEv"},
    {100, "_ZN12GestureMixin8setIsPenEP11QTouchEvent"},
    {124, "_ZN10TapGesture7setHeldEb"},
    {128, "_Z5inputv"},
    {146, "_ZNK10TapGesture14allowDoubleTapEv"},
    {160, "_ZN12GestureMixin12setTimestampEm"},
    {174, "_ZNK11QTouchEvent10TouchPoint8scenePosEv"},
    {254, "_ZN10TapGesture11setPositionERK6QPoint"},
    {262, "_ZN10TapGesture10setPressedEb"},
    {274, "_ZN12GestureMixin12setTimestampEm"},
    {288, "_ZNK11QTouchEvent10TouchPoint8scenePosEv"},
    {372, "_ZNK20TapGestureRecognizer15withinToleranceERK6QPointPK10TapGestureb"},
    {388, "_ZN12GestureMixin12setTimestampEm"},
    {394, "_ZNK10TapGesture9isPressedEv"},
    {406, "_ZNK10TapGesture14allowDoubleTapEv"},
    {418, "_ZN10TapGesture10stopTimersEv"},
    {432, "_ZNK11QTouchEvent10TouchPoint8scenePosEv"},
    {518, "_ZNK20TapGestureRecognizer15withinToleranceERK6QPointPK10TapGestureb"},
    {626, "_ZN12GestureMixin9timestampEv"},
    {642, "_ZN12GestureMixin9timestampEv"},
    {670, "_ZNK11QTouchEvent10TouchPoint8scenePosEv"},
    {752, "_ZNK20TapGestureRecognizer15withinToleranceERK6QPointPK10TapGestureb"},
    {764, "_ZNK10TapGesture16doubleTapTimerIDEv"},
    {772, "_ZN7QObject9killTimerEi"},
    {780, "_ZN10TapGesture19setDoubleTapTimerIDEi"},
    {786, "_ZN10TapGesture10stopTimersEv"},
    {794, "_ZN10TapGesture9setDoubleEb"},
    {980, "_Z5inputv"},
    {1022, "_ZNK14QMessageLogger5debugEv"},
    {1032, "_ZN6QDebuglsEPKc"},
    {1038, "_ZN6QDebuglsEm"},
    {1046, "_ZN6QDebuglsEPKc"},
    {1054, "_ZN12GestureMixin9timestampEv"},
    {1062, "_ZN6QDebuglsEm"},
    {1070, "_ZN6QDebuglsEPKc"},
    {1082, "_ZN12GestureMixin9timestampEv"},
    {1094, "_ZN11QTextStreamlsEi"},
    {1112, "_ZN6QDebugD1Ev"},
    {1120, "_ZNK10TapGesture16doubleTapTimerIDEv"},
    {1138, "_ZN7QObject10startTimerEiN2Qt9TimerTypeE"},
    {1146, "_ZN10TapGesture19setDoubleTapTimerIDEi"},
    {1160, "_ZNK11QTouchEvent10TouchPoint8scenePosEv"},
    {1238, "_ZN10TapGesture11setPositionERK6QPoint"},
    {1246, "_ZN10TapGesture10setPressedEb"},
    {1392, "_ZN11QTextStreamlsEc"},
    {1444, "_ZN6QDebugD1Ev"},
    {1448, "__cxa_end_cleanup"},
};
static constexpr LiteralTarget recognizeTouchTargets[] = {
    {1452, 1004, "/export/jenkins/n/Nickel/src/ui/common/gesture/TapGestureRecognizer.cpp", 72},
    {1456, 1014, "QGestureRecognizer::Result TapGestureRecognizer::recognize(TapGesture*, QObject*, QTouchEvent*)", 96},
    {1460, 1034, "current timestamp:", 19},
    {1464, 1048, "previous timestamp:", 20},
    {1468, 1072, "interval:", 10},
};
static constexpr CodeReference recognizeEventCalls[] = {
    {30, "_ZNK12GestureMixin7watchedEv"},
    {42, "_ZN20TapGestureRecognizer9recognizeEP10TapGestureP7QObjectP11QTimerEvent"},
    {66, "_ZN20TapGestureRecognizer9recognizeEP10TapGestureP7QObjectP11QTouchEvent"},
};
static constexpr CodeReference resetCalls[] = {
    {16, "_ZN10TapGesture10stopTimersEv"},
    {24, "_ZN10TapGesture7setHeldEb"},
    {32, "_ZN10TapGesture9setDoubleEb"},
    {40, "_ZN10TapGesture10setPressedEb"},
    {46, "_ZNK12GestureMixin6deviceEv"},
    {54, "_ZN12GestureMixin9setDeviceEP12QTouchDevice"},
    {62, "_ZN8QGesture22setGestureCancelPolicyENS_19GestureCancelPolicyE"},
    {70, "_ZN10TapGesture16setAllowMovementEb"},
    {78, "_ZN12GestureMixin8setIsPenEb"},
    {92, "_ZN10TapGesture11setPositionERK6QPoint"},
    {100, "_ZN18QGestureRecognizer5resetEP8QGesture"},
};
static constexpr CodeReference createCalls[] = {
    {24, "_Znwj"},
    {32, "_ZN10TapGestureC1EP7QObject"},
    {54, "_ZN10TapGesture10stopTimersEv"},
    {62, "_ZN10TapGesture7setHeldEb"},
    {70, "_ZN10TapGesture9setDoubleEb"},
    {78, "_ZN10TapGesture10setPressedEb"},
    {84, "_ZNK12GestureMixin6deviceEv"},
    {92, "_ZN12GestureMixin9setDeviceEP12QTouchDevice"},
    {100, "_ZN8QGesture22setGestureCancelPolicyENS_19GestureCancelPolicyE"},
    {108, "_ZN10TapGesture16setAllowMovementEb"},
    {116, "_ZN12GestureMixin8setIsPenEb"},
    {130, "_ZN10TapGesture11setPositionERK6QPoint"},
    {138, "_ZN18QGestureRecognizer5resetEP8QGesture"},
    {146, "_ZN12GestureMixin10setWatchedEP7QObject"},
    {166, "_ZN7QWidget12setAttributeEN2Qt15WidgetAttributeEb"},
    {186, "_ZdlPv"},
    {190, "__cxa_end_cleanup"},
};
static constexpr LiteralTarget createTargets[] = {
    {196, 46, "_ZN20TapGestureRecognizer5resetEP8QGesture", 0},
};

struct Method { const char *symbol; CodeSignature code; };
static constexpr Method methods[] = {
    {"_ZN10TapGestureC1EP7QObject",
        {136, 128, 20, "006e17d99989fdce599e2e9d6ed806406e132197aaecdf0e9d5ef01c72af2ea2",
         constructCalls, count(constructCalls), constructData, count(constructData)}},
    {"_ZN10TapGesture11setPositionERK6QPoint",
        {22, 0, 0, "50cc235d0cb72b9b4ed417443e0d0e7585e71b4bd4ae4b9d9217afa8c1d89621",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture8positionEv",
        {24, 0, 0, "6d9ade695f59c52a038589f8b9c874f63f7a439814ec84df7d00865c15cac6f3",
         nullptr, 0, nullptr, 0}},
    {"_ZN10TapGesture7setHeldEb",
        {16, 0, 0, "9fa94a3de8179b6888d204d093b8a348f0717b07e63fd85af58b3601baa7aa5d",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture6isHeldEv",
        {16, 0, 0, "af399592974e97223789860e1ae742729420b6402977d76692639c081e919836",
         nullptr, 0, nullptr, 0}},
    {"_ZN10TapGesture19startLongPressTimerEv",
        {16, 0, 0, "43a7eb85adcf3f2f8a8a1e3e2cd057a1046107c34f5fd6fe6edb71bda97efc96",
         startLongPressTimerCalls, count(startLongPressTimerCalls), nullptr, 0}},
    {"_ZN10TapGesture18stopLongPressTimerEv",
        {16, 0, 0, "43a7eb85adcf3f2f8a8a1e3e2cd057a1046107c34f5fd6fe6edb71bda97efc96",
         stopLongPressTimerCalls, count(stopLongPressTimerCalls), nullptr, 0}},
    {"_ZNK10TapGesture21longPressTimerElapsedEv",
        {34, 0, 0, "af23e07b5eb7e3cccd4f9a64fdf97e2a45285c0753e59356055798426fe47b35",
         longPressTimerCalls, count(longPressTimerCalls), nullptr, 0}},
    {"_ZN10TapGesture16setAllowMovementEb",
        {16, 0, 0, "99add5b0e0e9c23f0f009d37f6716b009a8c991308b728ad047b630a2cff68a1",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture13allowMovementEv",
        {16, 0, 0, "00e82bae0a1a5d3601c3b1efd8b025028414736bf77705268c82b49b6c47f72a",
         nullptr, 0, nullptr, 0}},
    {"_ZN10TapGesture10stopTimersEv",
        {14, 0, 0, "8aee98ab5c3322be20d30a03ad758f3a40ea63844a6033e539ee16ec0c0033ba",
         stopTimersCalls, count(stopTimersCalls), nullptr, 0}},
    {"_ZN10TapGestureD1Ev",
        {80, 72, 14, "e4b11f22069d72c2c141db78d0b4ae446058732ece034db598a6d46d15238810",
         destroyCalls, count(destroyCalls), destroyData, count(destroyData)}},
    {"_ZN10TapGestureD0Ev",
        {20, 0, 0, "09f34832b666e97654e31257c6cbf964a99e05b320f1f877b58542ca71ea5abd",
         disposeCalls, count(disposeCalls), nullptr, 0}},
    {"_ZN10TapGesture9setDoubleEb",
        {16, 0, 0, "f6921ba6af79721642a36c9443649fa3b3ab43f0dc41827ff6185369e3e10463",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture8isDoubleEv",
        {16, 0, 0, "c960d96cc40ff33c90337344ccd3a6d187110cd32a31b16d8c1be48cd23192d7",
         nullptr, 0, nullptr, 0}},
    {"_ZN10TapGesture10setPressedEb",
        {16, 0, 0, "6f26d4dfd620056bc14620682808d9a04bf8d901c40b18b3d0ec1332d53ef4e5",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture9isPressedEv",
        {16, 0, 0, "3d995dddea7642f9b5e6242cdbb05f805b882d85b39bf50fcbcf35448236be8d",
         nullptr, 0, nullptr, 0}},
    {"_ZN10TapGesture17setAllowDoubleTapEb",
        {16, 0, 0, "03cf0249cc5e8f9b0d8c3ca42a91e1bd3c5fc27c3ad96a1cf09229cbe5847403",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture14allowDoubleTapEv",
        {16, 0, 0, "e77193a31c0291927f6d0ff5b74d22753ffcbaf47a417c10190718535dfc1b22",
         nullptr, 0, nullptr, 0}},
    {"_ZN10TapGesture19setDoubleTapTimerIDEi",
        {14, 0, 0, "41838fd424af6a22fc0713757c6ed6400b6512893e6ca4070399ed283b114960",
         nullptr, 0, nullptr, 0}},
    {"_ZNK10TapGesture16doubleTapTimerIDEv",
        {14, 0, 0, "8dca8a0d176b9a5111facf4e2489e1401d87490d39c9a94fba8f07186c48bc11",
         nullptr, 0, nullptr, 0}},
    {"_ZN20TapGestureRecognizer9recognizeEP10TapGestureP7QObjectP11QTimerEvent",
        {178, 0, 0, "c1e647b7dade74273b19929e8359ac303490f5b62253f37f48d8631b4ffdcfaf",
         recognizeTimerCalls, count(recognizeTimerCalls), nullptr, 0}},
    {"_ZN20TapGestureRecognizer9recognizeEP10TapGestureP7QObjectP11QTouchEvent",
        {1472, 0, 0, "2fbb25679e2281a5cd5b113d81ed96b1c8a2a14882c4f0be20a6a29bab06ca12",
         recognizeTouchCalls, count(recognizeTouchCalls), nullptr, 0, recognizeTouchTargets, count(recognizeTouchTargets)}},
    {"_ZN20TapGestureRecognizer9recognizeEP8QGestureP7QObjectP6QEvent",
        {76, 0, 0, "6d948245104fbe1dfdbac45e811f135fafb7b38da1e260cd67469674d1a384a6",
         recognizeEventCalls, count(recognizeEventCalls), nullptr, 0}},
    {"_ZN20TapGestureRecognizer5resetEP8QGesture",
        {110, 0, 0, "aebed76779e73b0e36fc91802a807159fca8210e065464ccea553ae0ff8ea77d",
         resetCalls, count(resetCalls), nullptr, 0}},
    {"_ZN20TapGestureRecognizer6createEP7QObject",
        {200, 0, 0, "0e0908f01c8dff4e51aa9fa847090de6986a64e69f420e86ec459bb81daefd83",
         createCalls, count(createCalls), nullptr, 0, createTargets, count(createTargets)}},
};
} // namespace tapCode
} // namespace nfx

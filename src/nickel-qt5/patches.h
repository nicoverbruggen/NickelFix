#pragma once
#include <QObject>
#include "connectivity/wifi_idle.h"
bool nfx_enabled();
bool nfx_initialize();
namespace nfx {
bool installUsbHandoff(bool resume);
bool releaseUsbHandoff();
bool ownsUsbHandoff();
}
#include "sync/price_sync.h"

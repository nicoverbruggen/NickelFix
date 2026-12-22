#include "../src/nickel-qt5/connectivity/usb_handoff.h"
#include <cstdlib>
#include <string>

using nfx::UsbHandoff;
using nfx::UsbStorage;
static void require(bool ok) { if (!ok) std::abort(); }

struct Device {
    UsbStorage state = UsbStorage::Local;
    std::string calls;
    int busy = 0, error = 0;
    bool unplugOnUnmount = false, unplugOnWait = false, loseOwnership = false;
    bool flushed = true, cable = true, bind = true, stop = true, remount = true;
    UsbStorage storage() const { return state; }
    bool flush() {
        calls += 'F';
        if (loseOwnership) state = UsbStorage::Unknown;
        return flushed;
    }
    bool cablePresent() const { return cable; }
    bool waitForRetry() {
        calls += 'W';
        if (unplugOnWait) cable = false;
        return true;
    }
    int unmount() {
        calls += 'U';
        require(state == UsbStorage::Local);
        if (error) return error;
        if (unplugOnUnmount) cable = false;
        if (busy > 0) { --busy; return EBUSY; }
        state = UsbStorage::Detached;
        return 0;
    }
    bool enableExport() {
        calls += 'E';
        require(state == UsbStorage::Detached && cable);
        state = UsbStorage::Exported;
        return bind;
    }
    bool disableExport() {
        calls += 'D';
        require(state == UsbStorage::Exported || state == UsbStorage::Partial);
        if (stop) state = UsbStorage::Detached;
        return stop;
    }
    bool mount() {
        calls += 'M';
        require(state == UsbStorage::Detached);
        if (remount) state = UsbStorage::Local;
        return remount;
    }
};

int main() {
    require(!nfx::usbWarning(false, true, false));
    require(nfx::usbWarning(true, true, false));
    require(nfx::usbWarning(true, false, true));
    require(!nfx::usbWarning(true, false, false));
    UsbHandoff usb;
    Device d;
    d.busy = 2;
    require(!usb.connect(d) && usb.disconnect(d) && d.calls == "FUWU");
    d.busy = 1;
    d.calls.clear();
    require(usb.connect(d) && !usb.connect(d) && d.calls == "FUWUE");
    require(usb.disconnect(d) && usb.disconnect(d) && d.calls == "FUWUEDM");

    d = Device{};
    d.flushed = false;
    require(!usb.connect(d) && usb.disconnect(d) && d.calls == "F");
    d = Device{};
    d.cable = false;
    require(!usb.connect(d) && d.calls.empty());
    d = Device{};
    d.loseOwnership = true;
    require(!usb.connect(d) && !usb.disconnect(d) && d.calls == "F");
    d = Device{};
    d.error = EIO;
    require(!usb.connect(d) && usb.disconnect(d) && d.calls == "FU");
    d = Device{};
    d.busy = 1;
    d.unplugOnWait = true;
    require(!usb.connect(d) && usb.disconnect(d) && d.calls == "FUW");
    d = Device{};
    d.unplugOnUnmount = true;
    require(!usb.connect(d) && d.calls == "FUM");
    d = Device{};
    d.bind = false;
    d.stop = false;
    require(!usb.connect(d) && d.calls == "FUED");
    require(!usb.connect(d) && !usb.disconnect(d) && d.calls == "FUEDD");
    d.stop = true;
    d.remount = false;
    require(!usb.disconnect(d) && !usb.connect(d) && d.calls == "FUEDDDM");
    d.remount = true;
    require(usb.disconnect(d) && d.calls == "FUEDDDMM");

    d = Device{};
    d.state = UsbStorage::Exported;
    require(!usb.connect(d) && !usb.disconnect(d) && d.calls.empty());
    d.state = UsbStorage::Partial;
    require(!usb.disconnect(d) && d.calls.empty());
    // Separate helper processes recover an ejected LUN from a saved ticket.
    UsbHandoff remove(true);
    require(remove.disconnect(d) && !remove.pending() && d.calls == "DM");
    d.calls.clear();
    d.state = UsbStorage::Unknown;
    require(!usb.connect(d) && !usb.disconnect(d) && d.calls.empty());
    d.state = UsbStorage::Local;
    require(usb.connect(d));
    d.state = UsbStorage::Unknown;
    require(!usb.disconnect(d) && d.calls == "FUE");
}

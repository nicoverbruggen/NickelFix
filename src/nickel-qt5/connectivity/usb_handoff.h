#pragma once
#include <cerrno>

namespace nfx {
// A surviving ticket can mean an active transfer or an interrupted helper.
inline const char *usbWarning(bool resume, bool pending, bool failed) {
    if (pending && (resume || failed))
        return "USB handoff is pending. Eject the reader if connected, then unplug it. Restart if storage stays unavailable.";
    return failed ? "USB storage is unavailable. Unplug the reader and try again." : nullptr;
}

// Single internal partition on MediaTek.
// Serialize add/remove on one worker. Unknown includes conflicting mounts,
// a different partition, an unreadable controller and another USB owner.
enum class UsbStorage { Local, Detached, Exported, Partial, Unknown };

class UsbHandoff {
public:
    explicit UsbHandoff(bool pending = false) : ownsTransition_(pending) {}
    bool pending() const { return ownsTransition_; }

    // The adapter must verify the partition and controller on each observation.
    // unmount() returns zero or a positive errno and never uses lazy detach.
    template<class Device>
    bool connect(Device &device) {
        const auto ready = [&device] {
            return device.cablePresent() && device.storage() == UsbStorage::Local;
        };
        if (ownsTransition_ || !ready() || !device.flush() || !ready())
            return false;
        int error = device.unmount();
        if (error == EBUSY && device.waitForRetry() && ready())
            error = device.unmount();
        if (error)
            return false;

        ownsTransition_ = true;
        if (device.storage() == UsbStorage::Detached && device.cablePresent()
            && device.enableExport() && device.storage() == UsbStorage::Exported
            && device.cablePresent())
            return true;

        // A failed bind can leave a live controller. Undo it before mounting.
        disconnect(device);
        return false;
    }

    template<class Device>
    bool disconnect(Device &device) {
        // Nickel sends remove even after a rejected add. Never run the stock
        // repair/remount path on a partition that stayed mounted.
        if (!ownsTransition_)
            return device.storage() == UsbStorage::Local;
        auto state = device.storage();
        if (state == UsbStorage::Exported || state == UsbStorage::Partial) {
            if (!device.disableExport())
                return false;
            state = device.storage();
        }
        if (state == UsbStorage::Detached) {
            if (!device.mount())
                return false;
            state = device.storage();
        }
        if (state != UsbStorage::Local)
            return false;
        ownsTransition_ = false;
        return true;
    }

private:
    bool ownsTransition_ = false;
};
}

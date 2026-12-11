// SPDX-License-Identifier: GPL-2.0-or-later
#include "citra_qt/util/relative_aim_mouse.h"
#include "mm3d/first_person_aim.h"
#include <QGuiApplication>
#include <QWidget>
#include <X11/Xlib.h>
#include <X11/extensions/XInput2.h>
#include <wayland-client.h>
#include "pointer-constraints-unstable-v1-client-protocol.h"
#include "relative-pointer-unstable-v1-client-protocol.h"
#include <cstring>
#include <map>

namespace {
class X11Mouse final : public RelativeAimMouse {
public:
    Display* events{};
    Display* qt_display{};
    int opcode{};
    bool grabbed{};
    std::map<int, std::array<bool, 2>> relative_axes;

    const std::array<bool, 2>& RelativeAxes(int device) {
        auto [it, inserted] = relative_axes.try_emplace(device);
        if (inserted) {
            int count{};
            auto* info = XIQueryDevice(events, device, &count);
            if (info && count == 1) for (int i = 0; i < info->num_classes; ++i) {
                if (info->classes[i]->type != XIValuatorClass) continue;
                auto* axis = reinterpret_cast<XIValuatorClassInfo*>(info->classes[i]);
                if (axis->number >= 0 && axis->number < 2)
                    it->second[axis->number] = axis->mode == XIModeRelative;
            }
            if (info) XIFreeDeviceInfo(info);
        }
        return it->second;
    }
    bool Start(QWidget& widget, Display* connection) {
        // Read raw events on our own connection so Qt keeps its existing XI masks and event queue.
        qt_display = connection;
        if (!qt_display || !(events = XOpenDisplay(DisplayString(qt_display)))) return false;
        int event{}, error{}, major = 2, minor = 1;
        if (!XQueryExtension(events, "XInputExtension", &opcode, &event, &error) ||
            XIQueryVersion(events, &major, &minor) != Success) return false;
        unsigned char bits[XIMaskLen(XI_RawMotion)]{};
        XISetMask(bits, XI_RawMotion);
        XIEventMask mask{XIAllMasterDevices, sizeof(bits), bits};
        if (XISelectEvents(events, DefaultRootWindow(events), &mask, 1) != Success) return false;
        XFlush(events);
        const Window window = widget.winId();
        grabbed = XGrabPointer(qt_display, window, True, PointerMotionMask | ButtonPressMask | ButtonReleaseMask,
                               GrabModeAsync, GrabModeAsync, window, None, CurrentTime) == GrabSuccess;
        return grabbed;
    }
    void Poll() override {
        while (XPending(events)) {
            XEvent e;
            XNextEvent(events, &e);
            if (e.type != GenericEvent || e.xcookie.extension != opcode || !XGetEventData(events, &e.xcookie)) continue;
            if (e.xcookie.evtype == XI_RawMotion) {
                auto& motion = *static_cast<XIRawEvent*>(e.xcookie.data);
                const auto* value = motion.raw_values;
                double axes[2]{};
                const auto& relative = RelativeAxes(motion.sourceid);
                for (int axis = 0; axis < 2 && axis < motion.valuators.mask_len * 8; ++axis) {
                    if (!XIMaskIsSet(motion.valuators.mask, axis)) continue;
                    if (relative[axis]) axes[axis] = *value;
                    ++value;
                }
                MM3D::FirstPersonAim::mouse.Move(axes[0], axes[1]);
            }
            XFreeEventData(events, &e.xcookie);
        }
    }
    ~X11Mouse() override {
        if (grabbed) { XUngrabPointer(qt_display, CurrentTime); XFlush(qt_display); }
        if (events) XCloseDisplay(events);
    }
};

class WaylandMouse final : public RelativeAimMouse {
public:
    wl_display* display{};
    wl_event_queue* queue{};
    wl_registry* registry{};
    wl_seat* seat{};
    wl_pointer* pointer{};
    zwp_relative_pointer_manager_v1* relative_manager{};
    zwp_pointer_constraints_v1* constraints{};
    zwp_locked_pointer_v1* lock{};
    zwp_relative_pointer_v1* relative{};
    bool locked{};

    static void Global(void* data, wl_registry* registry, uint32_t id, const char* name, uint32_t version) {
        auto& self = *static_cast<WaylandMouse*>(data);
        if (!self.seat && std::strcmp(name, "wl_seat") == 0) {
            self.seat = static_cast<wl_seat*>(wl_registry_bind(registry, id, &wl_seat_interface, std::min(version, 5u)));
            static const wl_seat_listener seats{Capabilities, [](void*, wl_seat*, const char*) {}};
            wl_seat_add_listener(self.seat, &seats, &self);
        } else if (std::strcmp(name, "zwp_relative_pointer_manager_v1") == 0)
            self.relative_manager = static_cast<zwp_relative_pointer_manager_v1*>(
                wl_registry_bind(registry, id, &zwp_relative_pointer_manager_v1_interface, 1));
        else if (std::strcmp(name, "zwp_pointer_constraints_v1") == 0)
            self.constraints = static_cast<zwp_pointer_constraints_v1*>(
                wl_registry_bind(registry, id, &zwp_pointer_constraints_v1_interface, 1));
    }
    static void Capabilities(void* data, wl_seat* seat, uint32_t caps) {
        auto& self = *static_cast<WaylandMouse*>(data);
        if (!self.pointer && (caps & WL_SEAT_CAPABILITY_POINTER)) self.pointer = wl_seat_get_pointer(seat);
    }
    bool Start(wl_display* connection, wl_surface* surface) {
        display = connection;
        if (!display || !surface || !(queue = wl_display_create_queue(display))) return false;
        auto* wrapper = static_cast<wl_display*>(wl_proxy_create_wrapper(display));
        if (!wrapper) return false;
        wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(wrapper), queue);
        registry = wl_display_get_registry(wrapper);
        wl_proxy_wrapper_destroy(wrapper);
        static const wl_registry_listener globals{Global, [](void*, wl_registry*, uint32_t) {}};
        wl_registry_add_listener(registry, &globals, this);
        if (wl_display_roundtrip_queue(display, queue) < 0 || !seat || !relative_manager || !constraints) return false;
        if (wl_display_roundtrip_queue(display, queue) < 0 || !pointer) return false;
        relative = zwp_relative_pointer_manager_v1_get_relative_pointer(relative_manager, pointer);
        static const zwp_relative_pointer_v1_listener moves{[](void* data, zwp_relative_pointer_v1*,
                uint32_t, uint32_t, wl_fixed_t, wl_fixed_t, wl_fixed_t dx, wl_fixed_t dy) {
            if (static_cast<WaylandMouse*>(data)->locked)
                MM3D::FirstPersonAim::mouse.Move(wl_fixed_to_double(dx), wl_fixed_to_double(dy));
        }};
        zwp_relative_pointer_v1_add_listener(relative, &moves, this);
        lock = zwp_pointer_constraints_v1_lock_pointer(constraints, surface, pointer, nullptr,
                                                        ZWP_POINTER_CONSTRAINTS_V1_LIFETIME_PERSISTENT);
        static const zwp_locked_pointer_v1_listener locks{
            [](void* d, zwp_locked_pointer_v1*) { static_cast<WaylandMouse*>(d)->locked = true; },
            [](void* d, zwp_locked_pointer_v1*) { static_cast<WaylandMouse*>(d)->locked = false; }};
        zwp_locked_pointer_v1_add_listener(lock, &locks, this);
        wl_display_flush(display);
        return true;
    }
    void Poll() override { wl_display_dispatch_queue_pending(display, queue); }
    ~WaylandMouse() override {
        if (lock) zwp_locked_pointer_v1_destroy(lock);
        if (relative) zwp_relative_pointer_v1_destroy(relative);
        if (constraints) zwp_pointer_constraints_v1_destroy(constraints);
        if (relative_manager) zwp_relative_pointer_manager_v1_destroy(relative_manager);
        if (pointer) {
            if (wl_pointer_get_version(pointer) >= WL_POINTER_RELEASE_SINCE_VERSION) wl_pointer_release(pointer);
            else wl_pointer_destroy(pointer);
        }
        if (seat) {
            if (wl_seat_get_version(seat) >= WL_SEAT_RELEASE_SINCE_VERSION) wl_seat_release(seat);
            else wl_seat_destroy(seat);
        }
        if (registry) wl_registry_destroy(registry);
        if (queue) wl_event_queue_destroy(queue);
        if (display) wl_display_flush(display);
    }
};
}

std::unique_ptr<RelativeAimMouse> RelativeAimMouse::Capture(QWidget& surface, void* display, void* native_surface) {
    if (QGuiApplication::platformName() == QStringLiteral("xcb")) {
        auto mouse = std::make_unique<X11Mouse>();
        if (mouse->Start(surface, static_cast<Display*>(display))) return mouse;
    } else if (QGuiApplication::platformName().startsWith(QStringLiteral("wayland"))) {
        auto mouse = std::make_unique<WaylandMouse>();
        if (mouse->Start(static_cast<wl_display*>(display), static_cast<wl_surface*>(native_surface))) return mouse;
    }
    return {};
}

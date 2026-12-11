// SPDX-License-Identifier: GPL-2.0-or-later
#include "citra_qt/util/relative_aim_mouse.h"
#include "mm3d/first_person_aim.h"
#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
#include <QWidget>
#include <windows.h>

namespace {
class WindowsMouse final : public RelativeAimMouse, public QAbstractNativeEventFilter {
public:
    HWND target{};
    bool nativeEventFilter(const QByteArray&, void* event, qintptr*) override {
        const auto& msg = *static_cast<MSG*>(event);
        if (msg.hwnd == target && msg.message == WM_INPUT) {
            RAWINPUT raw{};
            UINT size = sizeof(raw);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(msg.lParam), RID_INPUT, &raw,
                                &size, sizeof(RAWINPUTHEADER)) == sizeof(raw) &&
                raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE))
                MM3D::FirstPersonAim::mouse.Move(raw.data.mouse.lLastX, raw.data.mouse.lLastY);
        }
        return false;
    }
    ~WindowsMouse() override {
        QCoreApplication::instance()->removeNativeEventFilter(this);
        RAWINPUTDEVICE remove{1, 2, RIDEV_REMOVE, nullptr};
        RegisterRawInputDevices(&remove, 1, sizeof(remove));
        ClipCursor(nullptr);
    }
};
}

std::unique_ptr<RelativeAimMouse> RelativeAimMouse::Capture(QWidget& surface, void*, void*) {
    const auto hwnd = reinterpret_cast<HWND>(surface.winId());
    RAWINPUTDEVICE device{1, 2, 0, hwnd};
    if (!RegisterRawInputDevices(&device, 1, sizeof(device))) return {};
    auto capture = std::make_unique<WindowsMouse>();
    capture->target = hwnd;
    RECT rect{};
    if (GetClientRect(hwnd, &rect)) {
        MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&rect), 2);
        ClipCursor(&rect);
    }
    QCoreApplication::instance()->installNativeEventFilter(capture.get());
    return capture;
}

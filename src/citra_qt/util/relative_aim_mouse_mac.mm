// SPDX-License-Identifier: GPL-2.0-or-later
#include "citra_qt/util/relative_aim_mouse.h"
#include "mm3d/first_person_aim.h"
#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <QWidget>

namespace {
class MacMouse final : public RelativeAimMouse {
public:
    id monitor{};
    ~MacMouse() override {
        if (monitor) [NSEvent removeMonitor:monitor];
        CGAssociateMouseAndMouseCursorPosition(true);
    }
};
}

std::unique_ptr<RelativeAimMouse> RelativeAimMouse::Capture(QWidget& surface, void*, void*) {
    NSWindow* window = [(__bridge NSView*)surface.winId() window];
    if (!window || CGAssociateMouseAndMouseCursorPosition(false) != kCGErrorSuccess) return {};
    auto capture = std::make_unique<MacMouse>();
    const auto moves = NSEventMaskMouseMoved | NSEventMaskLeftMouseDragged |
                       NSEventMaskRightMouseDragged | NSEventMaskOtherMouseDragged;
    capture->monitor = [NSEvent addLocalMonitorForEventsMatchingMask:moves handler:^NSEvent*(NSEvent* e) {
        if (e.window == window || (!e.window && NSApp.keyWindow == window)) {
            MM3D::FirstPersonAim::mouse.Move(e.deltaX, e.deltaY);
        }
        return e;
    }];
    if (!capture->monitor) return {};
    return capture;
}

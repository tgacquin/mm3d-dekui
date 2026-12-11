// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <memory>

class QWidget;

// Lifetime is restricted to a focused first-person view on the GUI thread.
class RelativeAimMouse {
public:
    virtual ~RelativeAimMouse() = default;
    virtual void Poll() {}
    static std::unique_ptr<RelativeAimMouse> Capture(QWidget& surface, void* display, void* native_surface);
};

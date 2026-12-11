// Copyright 2026 Citra Emulator Project / Azahar Emulator Project
// Licensed under GPLv2 or any later version
// Refer to the license.txt file included.

#import <AppKit/AppKit.h>
#import <QuartzCore/CAMetalLayer.h>
#import <qwindowdefs.h>

#ifdef ENABLE_MM3D_PRESENTATION
#import <QuartzCore/CADisplayLink.h>
#include "mm3d/camera_midpoint.h"
#include <QWindow>
API_AVAILABLE(macos(14.0))
@interface DekDisplayRate : NSObject
- (void)tick:(CADisplayLink*)link;
@end
@implementation DekDisplayRate
- (void)tick:(CADisplayLink*)link {
    using namespace MM3D;
    const int rate=NativeMenuRate::Active()?NativeMenuRate::TargetHz():
        CameraMidpoint::PresentPairs()?InterpolationRate::Target():0;
    if(link.preferredFrameRateRange.preferred!=rate)
        link.preferredFrameRateRange=rate?CAFrameRateRangeMake(rate,rate,rate):CAFrameRateRangeDefault;
}
@end
#endif
namespace MetalUtil {

void* CreateMetalLayer(WId winId,QWindow* window) {
    // Qt's MetalSurface QWindow on macOS does not always back the NSView
    // with a CAMetalLayer immediately; MoltenVK 1.3+ aborts in
    // MVKSurface::getNaturalExtent() if the layer is not CAMetalLayer.
    // Force-install a fresh CAMetalLayer on the view.
    CAMetalLayer* metalLayer = [CAMetalLayer layer];
    NSView* view = (__bridge NSView*)winId;
    view.wantsLayer = YES;
    view.layer = metalLayer;
#ifdef ENABLE_MM3D_PRESENTATION
    if (@available(macOS 14.0,*)) {
        if(window) {
            auto* target=[[DekDisplayRate alloc] init];
            auto* link=[view displayLinkWithTarget:target selector:@selector(tick:)];
            [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
            QObject::connect(window,&QObject::destroyed,[link]{[link invalidate];});
#if !__has_feature(objc_arc)
            [target release];
#endif
        }
    }
#endif
    return (__bridge void*)metalLayer;
}

} // namespace MetalUtil

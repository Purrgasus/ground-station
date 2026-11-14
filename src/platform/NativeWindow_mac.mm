#include "platform/NativeWindow.hpp"

#include <QEvent>
#include <QGuiApplication>
#include <QList>
#include <QWidget>

#import <AppKit/AppKit.h>

// Qt draws the whole window into one NSView (the window's content view). The native
// views added here are inserted *behind* that view, as siblings inside the window
// frame, so they only show through where Qt paints nothing.
//
// This file is compiled without ARC: views are retained by their superview, and the
// trackers below release their own reference when they go away.

namespace {

bool windowReady = false;

NSView *contentView(QWidget *widget) {
  return (__bridge NSView *)reinterpret_cast<void *>(widget->window()->winId());
}

NSColor *toNSColor(const QColor &c) {
  return [NSColor colorWithSRGBRed:c.redF() green:c.greenF() blue:c.blueF() alpha:c.alphaF()];
}

class GlassTracker : public QObject {
public:
  GlassTracker(QWidget *widget, NSView *backdrop) : QObject(widget), widget_(widget), backdrop_(backdrop) {
    widget->installEventFilter(this);
    sync();
  }

  ~GlassTracker() override {
    [backdrop_ removeFromSuperview];
    [backdrop_ release];
  }

  void setTint(const QColor &tint) {
    if (@available(macOS 26.0, *)) {
      if ([backdrop_ isKindOfClass:[NSGlassEffectView class]])
        static_cast<NSGlassEffectView *>(backdrop_).tintColor = toNSColor(tint);
    }
  }

protected:
  bool eventFilter(QObject *, QEvent *event) override {
    switch (event->type()) {
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::Show:
    case QEvent::Hide:
      sync();
      break;
    default:
      break;
    }
    return false;
  }

private:
  void sync() {
    NSView *content = contentView(widget_);
    const QPoint topLeft = widget_->mapTo(widget_->window(), QPoint(0, 0));
    const NSRect rect = NSMakeRect(topLeft.x(), topLeft.y(), widget_->width(), widget_->height());
    backdrop_.frame = [content convertRect:rect toView:backdrop_.superview];
    backdrop_.hidden = !widget_->isVisible();
  }

  QWidget *widget_;
  NSView *backdrop_;
};

QList<GlassTracker *> trackers;
QColor currentTint = Qt::transparent;

}  // namespace

namespace native {

bool hasGlass() { return windowReady; }

void setupWindow(QWidget *window) {
  if (QGuiApplication::platformName() != "cocoa")
    return;
  NSView *content = contentView(window);
  NSWindow *nsWindow = content.window;
  if (!nsWindow || !window->testAttribute(Qt::WA_TranslucentBackground))
    return;

  nsWindow.styleMask |= NSWindowStyleMaskFullSizeContentView;
  nsWindow.titlebarAppearsTransparent = YES;
  nsWindow.titleVisibility = NSWindowTitleHidden;
  nsWindow.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;

  NSView *frame = content.superview;
  NSVisualEffectView *material = [[NSVisualEffectView alloc] initWithFrame:frame.bounds];
  material.material = NSVisualEffectMaterialUnderWindowBackground;
  material.blendingMode = NSVisualEffectBlendingModeBehindWindow;
  material.state = NSVisualEffectStateFollowsWindowActiveState;
  material.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
  [frame addSubview:material positioned:NSWindowBelow relativeTo:content];
  [material release];

  const int fullHeight = int(content.frame.size.height);
  if (window->height() != fullHeight)
    window->resize(window->width(), fullHeight);

  windowReady = true;
}

void addGlass(QWidget *widget, qreal cornerRadius) {
  if (!windowReady)
    return;

  NSView *backdrop = nil;
  if (@available(macOS 26.0, *)) {
    NSGlassEffectView *glass = [[NSGlassEffectView alloc] initWithFrame:NSZeroRect];
    glass.cornerRadius = cornerRadius;
    backdrop = glass;
  } else {
    NSVisualEffectView *panel = [[NSVisualEffectView alloc] initWithFrame:NSZeroRect];
    panel.material = NSVisualEffectMaterialSidebar;
    panel.blendingMode = NSVisualEffectBlendingModeBehindWindow;
    panel.state = NSVisualEffectStateFollowsWindowActiveState;
    panel.wantsLayer = YES;
    panel.layer.cornerRadius = cornerRadius;
    panel.layer.masksToBounds = YES;
    backdrop = panel;
  }

  NSView *content = contentView(widget);
  [content.superview addSubview:backdrop positioned:NSWindowBelow relativeTo:content];

  auto *tracker = new GlassTracker(widget, backdrop);  // owned by the widget
  tracker->setTint(currentTint);
  trackers.append(tracker);
  QObject::connect(tracker, &QObject::destroyed, [tracker] { trackers.removeOne(tracker); });
}

void setGlassTint(const QColor &tint) {
  currentTint = tint;
  for (GlassTracker *tracker : trackers)
    tracker->setTint(tint);
}

}  // namespace native

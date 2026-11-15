#include "platform/Gamepad.hpp"

#import <GameController/GameController.h>

namespace {

GCController *currentController() {
  for (GCController *controller in [GCController controllers]) {
    if (controller.extendedGamepad)
      return controller;
  }
  return nil;
}

QString nameOf(GCController *controller) {
  NSString *name = controller.productCategory ?: controller.vendorName;
  return name ? QString::fromNSString(name) : QStringLiteral("Controller");
}

} // namespace

Gamepad::Gamepad(QObject *parent) : QObject(parent) {
  if (@available(macOS 11.3, *))
    GCController.shouldMonitorBackgroundEvents = YES;

  NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
  NSOperationQueue *main = [NSOperationQueue mainQueue];
  id connected = [center addObserverForName:GCControllerDidConnectNotification
                                     object:nil
                                      queue:main
                                 usingBlock:^(NSNotification *note) {
                                   GCController *controller = note.object;
                                   if (controller.extendedGamepad)
                                     emit connectionChanged(true, nameOf(controller));
                                 }];
  id disconnected = [center addObserverForName:GCControllerDidDisconnectNotification
                                        object:nil
                                         queue:main
                                    usingBlock:^(NSNotification *) {
                                      GCController *remaining = currentController();
                                      emit connectionChanged(remaining != nil,
                                                             remaining ? nameOf(remaining) : QString());
                                    }];
  observers_[0] = [connected retain];
  observers_[1] = [disconnected retain];
}

Gamepad::~Gamepad() {
  NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
  for (void *observer : observers_) {
    if (observer) {
      [center removeObserver:(id)observer];
      [(id)observer release];
    }
  }
}

GamepadState Gamepad::read() const {
  GamepadState s;
  GCExtendedGamepad *pad = currentController().extendedGamepad;
  if (!pad)
    return s;

  s.connected = true;
  s.leftX = pad.leftThumbstick.xAxis.value;
  s.leftY = pad.leftThumbstick.yAxis.value;
  s.rightX = pad.rightThumbstick.xAxis.value;
  s.rightY = pad.rightThumbstick.yAxis.value;
  s.l2 = pad.leftTrigger.value;
  s.r2 = pad.rightTrigger.value;
  s.cross = pad.buttonA.isPressed;
  s.circle = pad.buttonB.isPressed;
  s.square = pad.buttonX.isPressed;
  s.triangle = pad.buttonY.isPressed;
  s.l1 = pad.leftShoulder.isPressed;
  s.r1 = pad.rightShoulder.isPressed;
  return s;
}

QString Gamepad::name() const {
  GCController *controller = currentController();
  return controller ? nameOf(controller) : QString();
}

void Gamepad::setLight(const QColor &color) {
  if (color == light_)
    return;
  light_ = color;
  if (@available(macOS 11.0, *)) {
    GCController *controller = currentController();
    if (controller.light) {
      GCColor *value = [[GCColor alloc] initWithRed:color.redF() green:color.greenF() blue:color.blueF()];
      controller.light.color = value;
      [value release];
    }
  }
}

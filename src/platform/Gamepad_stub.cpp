#include <QtGlobal>

#ifndef Q_OS_MACOS

#include "platform/Gamepad.hpp"

Gamepad::Gamepad(QObject *parent) : QObject(parent) {}
Gamepad::~Gamepad() = default;
GamepadState Gamepad::read() const { return {}; }
QString Gamepad::name() const { return {}; }
void Gamepad::setLight(const QColor &) {}

#endif

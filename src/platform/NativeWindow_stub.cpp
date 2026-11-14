// Non-macOS builds: no native chrome. The macOS version is NativeWindow_mac.mm.
#include <QtGlobal>

#ifndef Q_OS_MACOS

#include "platform/NativeWindow.hpp"

namespace native {
bool hasGlass() { return false; }
void setupWindow(QWidget *) {}
void addGlass(QWidget *, qreal) {}
void setGlassTint(const QColor &) {}
}  // namespace native

#endif

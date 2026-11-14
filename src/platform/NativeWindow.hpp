#pragma once

#include <QColor>

class QWidget;

namespace native {

bool hasGlass();
void setupWindow(QWidget *window);
void addGlass(QWidget *widget, qreal cornerRadius);
void setGlassTint(const QColor &tint);
} // namespace native

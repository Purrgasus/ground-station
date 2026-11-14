#pragma once

#include <QPainter>
#include <QWidget>

#include "Theme.hpp"

class Separator : public QWidget {
public:
  explicit Separator(Qt::Orientation orientation = Qt::Horizontal,
                     QWidget *parent = nullptr)
      : QWidget(parent) {
    if (orientation == Qt::Horizontal)
      setFixedHeight(1);
    else
      setFixedWidth(1);
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter(this).fillRect(rect(), theme::separator());
  }
};

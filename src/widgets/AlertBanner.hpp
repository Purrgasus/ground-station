#pragma once

#include <QWidget>

#include "Theme.hpp"

class AlertBanner : public QWidget {
  Q_OBJECT
public:
  explicit AlertBanner(QWidget *parent = nullptr);

  void showAlert(theme::Level level, const QString &title,
                 const QString &detail = {});
  void clear();

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  theme::Level level_ = theme::Level::Off;
  QString title_;
  QString detail_;
};

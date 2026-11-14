#pragma once

#include <QWidget>
#include <vector>

#include "Theme.hpp"

class ReadoutList : public QWidget {
  Q_OBJECT
public:
  explicit ReadoutList(QWidget *parent = nullptr);

  void addSection(const QString &title);
  int addRow(const QString &label);
  void setValue(int row, const QString &value,
                theme::Level level = theme::Level::Off, bool dot = false);

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  struct Row {
    bool section = false;
    QString label;
    QString value = "-";
    theme::Level level = theme::Level::Off;
    bool dot = false;
  };
  std::vector<Row> rows_;
};

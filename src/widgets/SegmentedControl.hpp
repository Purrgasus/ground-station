#pragma once

#include <QStringList>
#include <QVariantAnimation>
#include <QWidget>

class SegmentedControl : public QWidget {
  Q_OBJECT
public:
  explicit SegmentedControl(const QStringList &labels,
                            QWidget *parent = nullptr);

  int currentIndex() const { return current_; }
  void
  setCurrentIndex(int index); // -1 = nothing selected; doesn't emit activated()

  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

signals:
  void activated(int index); // only when the user picks a segment

protected:
  void paintEvent(QPaintEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void mouseReleaseEvent(QMouseEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void changeEvent(QEvent *event) override;
  void focusInEvent(QFocusEvent *event) override;

private:
  int segmentAt(const QPoint &pos) const;
  QRectF segmentRect(qreal index) const;
  void choose(int index);

  QStringList labels_;
  int current_ = 0;
  int pressed_ = -1;
  bool keyboardFocus_ = false; // only keyboard focus shows a ring, as on macOS
  qreal thumb_ = 0;
  QVariantAnimation slide_;
};

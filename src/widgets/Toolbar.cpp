#include "widgets/Toolbar.hpp"

#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSerialPortInfo>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <functional>

#include "widgets/SegmentedControl.hpp"

namespace {

class PortComboBox : public QComboBox {
public:
  using QComboBox::QComboBox;
  std::function<void()> beforePopup;

  void showPopup() override {
    if (beforePopup)
      beforePopup();
    QComboBox::showPopup();
  }
};

} // namespace

Toolbar::Toolbar(QWidget *parent) : QWidget(parent) {
  setFixedHeight(52);
  auto *row = new QHBoxLayout(this);
  row->setContentsMargins(0, 0, 0, 0);
  row->setSpacing(10);

  auto *titles = new QVBoxLayout;
  titles->setSpacing(0);
  auto *title = new QLabel("Purrgasus", this);
  title->setFont(theme::font(15, QFont::Bold));
  subtitle_ = new QLabel(this);
  subtitle_->setFont(theme::font(11));
  titles->addStretch();
  titles->addWidget(title);
  titles->addWidget(subtitle_);
  titles->addStretch();
  row->addLayout(titles);
  row->addStretch(1);

  pages_ = new SegmentedControl({"Telemetry", "Tuning"}, this);
  row->addWidget(pages_);
  row->addStretch(1);

  auto *ports = new PortComboBox(this);
  ports->beforePopup = [this] { refreshPorts(); };
  ports->setMinimumWidth(170);
  ports->setToolTip("Serial port of the ground radio bridge");
  portCombo_ = ports;
  connectButton_ = new QPushButton("Connect", this);
  connectButton_->setMinimumWidth(96);
  recordButton_ = new QPushButton("Record", this);
  recordButton_->setCheckable(true);
  recordButton_->setMinimumWidth(110);
  recordButton_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
  recordButton_->setToolTip("Record telemetry to a CSV file (⌘R)");
  row->addWidget(portCombo_);
  row->addWidget(connectButton_);
  row->addWidget(recordButton_);

  refreshPorts();
  setConnected(false);
  setSubtitle("Not connected", theme::Level::Off);

  connect(pages_, &SegmentedControl::activated, this, &Toolbar::pageRequested);
  connect(connectButton_, &QPushButton::clicked, this, [this] {
    if (connected_)
      emit disconnectRequested();
    else
      emit connectRequested(portCombo_->currentText());
  });
  connect(recordButton_, &QPushButton::toggled, this, &Toolbar::recordToggled);
}

void Toolbar::refreshPorts() {
  const QString previous = portCombo_->currentText();
  const QSignalBlocker blocker(portCombo_);
  portCombo_->clear();
  portCombo_->addItem(kSimulatorPort);
  portCombo_->setItemData(0, "Fake aircraft for trying out the UI",
                          Qt::ToolTipRole);
  for (const auto &info : QSerialPortInfo::availablePorts()) {
    if (info.portName().startsWith("tty."))
      continue;

    portCombo_->addItem(info.portName());
    portCombo_->setItemData(portCombo_->count() - 1, info.description(),
                            Qt::ToolTipRole);
  }
  const int index = portCombo_->findText(previous);
  if (index >= 0)
    portCombo_->setCurrentIndex(index);
}

void Toolbar::setConnected(bool connected) {
  connected_ = connected;
  connectButton_->setText(connected ? "Disconnect" : "Connect");
  connectButton_->setDefault(!connected);
  portCombo_->setEnabled(!connected);
  recordButton_->setEnabled(connected);
}

void Toolbar::setPage(int index) { pages_->setCurrentIndex(index); }

void Toolbar::setSubtitle(const QString &text, theme::Level level) {
  if (text == subtitle_->text() && level == subtitleLevel_)
    return;
  subtitle_->setText(text);
  subtitleLevel_ = level;
  refreshColors();
}

void Toolbar::setRecording(bool recording, qint64 elapsedMs) {
  const QSignalBlocker blocker(recordButton_);
  recordButton_->setChecked(recording);
  if (recording) {
    const qint64 s = elapsedMs / 1000;
    recordButton_->setText(
        QString("Stop  %1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0')));
  } else {
    recordButton_->setText("Record");
  }
}

void Toolbar::refreshColors() {
  QPalette p = subtitle_->palette();
  p.setColor(QPalette::WindowText, subtitleLevel_ == theme::Level::Off
                                       ? theme::secondaryLabel()
                                       : theme::levelTextColor(subtitleLevel_));
  subtitle_->setPalette(p);
}

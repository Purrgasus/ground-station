#include "MainWindow.hpp"

#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyleHints>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Theme.hpp"
#include "platform/NativeWindow.hpp"
#include "sim/SimulatedAircraft.hpp"
#include "telemetry/EventDetector.hpp"
#include "platform/Gamepad.hpp"
#include "telemetry/PilotInput.hpp"
#include "telemetry/SerialLink.hpp"
#include "widgets/AlertBanner.hpp"
#include "widgets/CommandPanel.hpp"
#include "widgets/EventLog.hpp"
#include "widgets/HorizonWidget.hpp"
#include "widgets/OutputsPanel.hpp"
#include "widgets/PlotPanel.hpp"
#include "widgets/ReadoutList.hpp"
#include "widgets/Separator.hpp"
#include "widgets/Toolbar.hpp"
#include "widgets/TuningPanel.hpp"

namespace {

constexpr int kTargetFps = 120;
constexpr int kRefreshMs = 1000 / kTargetFps;
constexpr int kTextRefreshMs = 100;
constexpr int kCommandTimeoutMs = 1000;
constexpr const char *kReverseCommand = "Set servo direction";
constexpr qreal kGlassRadius = 16;
constexpr int kSidebarWidth = 272;
constexpr int kGlassInset = 8;

enum AttitudeSeries { kRoll, kRollTarget, kPitch, kPitchTarget };
enum RateSeries { kRollRate, kPitchRate, kYawRate };
enum TrackingSeries { kActual, kTarget };

class Backdrop : public QWidget {
public:
  using QWidget::QWidget;
  QWidget *glass = nullptr;

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF hole =
        glass ? QRectF(glass->mapTo(this, QPoint(0, 0)), glass->size())
              : QRectF();
    QPainterPath sidebar;
    sidebar.addRoundedRect(hole, kGlassRadius, kGlassRadius);
    if (!native::hasGlass()) {
      p.fillRect(rect(), theme::colors().base);
      p.fillPath(sidebar, theme::colors().mantle);
      return;
    }
    QPainterPath content;
    content.addRect(rect());
    p.fillPath(content.subtracted(sidebar), theme::colors().base);
  }
};

QLabel *heading(const QString &text, QWidget *parent = nullptr) {
  auto *label = new QLabel(text, parent);
  label->setFont(theme::font(13, QFont::DemiBold));
  return label;
}

QString titleCase(FlightState state) {
  QString name = stateName(state).toLower();
  name[0] = name[0].toUpper();
  return name;
}

QString minutesSeconds(qint64 ms) {
  const qint64 s = ms / 1000;
  return QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
}

QString duration(qint64 ms) {
  return ms < 1000 ? QString("%1 ms").arg(ms)
                   : QString("%1 s").arg(ms / 1000.0, 0, 'f', 1);
}

} // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
  setWindowTitle("Purrgasus");

#ifdef Q_OS_MACOS
  setAttribute(Qt::WA_TranslucentBackground);
  setWindowFlag(Qt::ExpandedClientAreaHint);
  setWindowFlag(Qt::NoTitleBarBackgroundHint);
  setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
#endif
  resize(1440, 900);
  setMinimumSize(1180, 760);

  sim_ = new SimulatedAircraft(this);
  serial_ = new SerialLink(this);
  gamepad_ = new Gamepad(this);
  pilot_ = new PilotInput(gamepad_, this);
  events_ = new EventDetector(this);
  commandTimeout_ = new QTimer(this);
  commandTimeout_->setSingleShot(true);
  refreshTimer_ = new QTimer(this);
  refreshTimer_->setInterval(kRefreshMs);
  refreshTimer_->setTimerType(Qt::PreciseTimer);

  buildUi();
  wireUp();

  winId(); // create the native window so the glass can be attached
  native::setupWindow(this);
  native::addGlass(glassPanel_, kGlassRadius);

  applyTheme();
  refreshTimer_->start();
  refresh();
  log_->add(Severity::Info,
            "Ready. Choose Simulator and click Connect to try it out.");
}

// --- Layout ---

void MainWindow::buildUi() {
  auto *backdrop = new Backdrop(this);
  auto *row = new QHBoxLayout(backdrop);
  row->setContentsMargins(0, 0, 0, 0);
  row->setSpacing(0);
  row->addWidget(buildSidebar());
  row->addWidget(buildMainArea(), 1);
  backdrop->glass = glassPanel_;
  setCentralWidget(backdrop);
}

QWidget *MainWindow::buildSidebar() {
  auto *sidebar = new QWidget;
  sidebar->setFixedWidth(kSidebarWidth);
  auto *outer = new QVBoxLayout(sidebar);
  outer->setContentsMargins(kGlassInset, kGlassInset, 0, kGlassInset);

  glassPanel_ = new QWidget;
  outer->addWidget(glassPanel_);
  auto *layout = new QVBoxLayout(glassPanel_);
  layout->setContentsMargins(16, 46, 16, 16);
  layout->setSpacing(0);

  readouts_ = new ReadoutList;
  readouts_->addSection("Aircraft");
  rowLink_ = readouts_->addRow("Link");
  rowMode_ = readouts_->addRow("Mode");
  rowMotor_ = readouts_->addRow("Motor");
  rowController_ = readouts_->addRow("Controller");
  readouts_->addSection("Power");
  rowBattery_ = readouts_->addRow("Battery");
  rowCell_ = readouts_->addRow("Per cell");
  rowThrottle_ = readouts_->addRow("Throttle");
  readouts_->addSection("Telemetry");
  rowPackets_ = readouts_->addRow("Packets");
  rowLoss_ = readouts_->addRow("Packet loss");
  rowUplink_ = readouts_->addRow("Uplink");
  rowAge_ = readouts_->addRow("Data age");
  rowLoop_ = readouts_->addRow("Control loop");
  rowFlightTime_ = readouts_->addRow("Flight time");
  layout->addWidget(readouts_);
  layout->addStretch();

  auto *controlTitle = secondaryLabel("Control", 11);
  controlTitle->setFont(theme::font(11, QFont::DemiBold));
  layout->addWidget(controlTitle);
  layout->addSpacing(8);
  commands_ = new CommandPanel;
  layout->addWidget(commands_);
  return sidebar;
}

QWidget *MainWindow::buildMainArea() {
  auto *area = new QWidget;
  auto *layout = new QVBoxLayout(area);
  layout->setContentsMargins(24, 0, 24, 0);
  layout->setSpacing(0);

  toolbar_ = new Toolbar;
  layout->addWidget(toolbar_);
  alert_ = new AlertBanner;
  layout->addWidget(alert_);

  pages_ = new QStackedWidget;
  pages_->addWidget(buildTelemetryPage());
  pages_->addWidget(buildTuningPage());
  layout->addWidget(pages_, 1);

  layout->addWidget(buildEventsDrawer());
  return area;
}

QWidget *MainWindow::buildTelemetryPage() {
  auto *page = new QWidget;
  auto *row = new QHBoxLayout(page);
  row->setContentsMargins(0, 16, 0, 16);
  row->setSpacing(36);

  auto *instruments = new QVBoxLayout;
  instruments->setSpacing(0);
  horizon_ = new HorizonWidget;
  instruments->addWidget(horizon_, 1);
  instruments->addSpacing(20);
  instruments->addWidget(heading("Outputs"));
  instruments->addSpacing(8);
  outputs_ = new OutputsPanel;
  instruments->addWidget(outputs_);
  auto *left = new QWidget;
  left->setFixedWidth(340);
  left->setLayout(instruments);
  row->addWidget(left);

  auto *charts = new QVBoxLayout;
  charts->setSpacing(0);
  auto *controls = new QHBoxLayout;
  controls->setSpacing(8);
  controls->addStretch();
  auto *windowCombo = new QComboBox;
  for (const auto &[label, seconds] : {std::pair{"Last 10 s", 10},
                                       {"Last 30 s", 30},
                                       {"Last minute", 60},
                                       {"Last 2 minutes", 120}})
    windowCombo->addItem(label, seconds);
  windowCombo->setCurrentIndex(1);
  windowCombo->setToolTip("How much history the charts show");
  pauseButton_ = new QPushButton("Pause");
  pauseButton_->setCheckable(true);
  pauseButton_->setToolTip(
      "Freeze the charts (P). Data is still received and recorded.");
  controls->addWidget(windowCombo);
  controls->addWidget(pauseButton_);
  charts->addLayout(controls);
  charts->addSpacing(8);

  attitudePlot_ = new PlotPanel("Attitude", "degrees");
  attitudePlot_->addSeries("Roll", [] { return theme::colors().blue; });
  attitudePlot_->addSeries(
      "target", [] { return theme::colors().blue; }, Qt::DashLine);
  attitudePlot_->addSeries("Pitch", [] { return theme::colors().pink; });
  attitudePlot_->addSeries(
      "target", [] { return theme::colors().pink; }, Qt::DashLine);
  attitudePlot_->setYRange(-30, 30);

  ratesPlot_ = new PlotPanel("Body rates", "degrees/s");
  ratesPlot_->addSeries("Roll", [] { return theme::colors().blue; });
  ratesPlot_->addSeries("Pitch", [] { return theme::colors().pink; });
  ratesPlot_->addSeries("Yaw", [] { return theme::colors().green; });
  ratesPlot_->setYRange(-40, 40);

  batteryPlot_ = new PlotPanel("Battery", "volts");
  batteryPlot_->addSeries("Pack", [] { return theme::colors().yellow; });
  batteryPlot_->addReferenceLine(
      limits::kCells * limits::kCellWarnV,
      [] { return theme::levelTextColor(theme::Level::Warn); }, "Low");
  batteryPlot_->addReferenceLine(
      limits::kCells * limits::kCellCritV,
      [] { return theme::levelTextColor(theme::Level::Crit); }, "Critical");
  batteryPlot_->setYRange(13.5, 17);

  charts->addWidget(attitudePlot_, 3);
  charts->addSpacing(14);
  charts->addWidget(new Separator);
  charts->addSpacing(14);
  charts->addWidget(ratesPlot_, 2);
  charts->addSpacing(14);
  charts->addWidget(new Separator);
  charts->addSpacing(14);
  charts->addWidget(batteryPlot_, 2);
  row->addLayout(charts, 1);

  connect(windowCombo, &QComboBox::currentIndexChanged, this,
          [this, windowCombo] {
            const int seconds = windowCombo->currentData().toInt();
            for (auto *plot : {attitudePlot_, ratesPlot_, batteryPlot_})
              plot->setWindowSeconds(seconds);
          });
  return page;
}

QWidget *MainWindow::buildTuningPage() {
  auto *page = new QWidget;
  auto *row = new QHBoxLayout(page);
  row->setContentsMargins(0, 16, 0, 16);
  row->setSpacing(36);

  tuning_ = new TuningPanel;
  tuning_->setFixedWidth(300);
  row->addWidget(tuning_);

  auto *charts = new QVBoxLayout;
  charts->setSpacing(0);
  auto *tip = secondaryLabel("Switch to Stabilize, change a gain and click "
                             "Apply. The closer the solid line "
                             "follows the dashed target, the better the tune.");
  tip->setWordWrap(true);
  charts->addWidget(tip);
  charts->addSpacing(14);

  tuneRollPlot_ = new PlotPanel("Roll", "degrees");
  tuneRollPlot_->addSeries("Actual", [] { return theme::colors().blue; });
  tuneRollPlot_->addSeries(
      "Target", [] { return theme::secondaryLabel(); }, Qt::DashLine);
  tunePitchPlot_ = new PlotPanel("Pitch", "degrees");
  tunePitchPlot_->addSeries("Actual", [] { return theme::colors().pink; });
  tunePitchPlot_->addSeries(
      "Target", [] { return theme::secondaryLabel(); }, Qt::DashLine);
  for (auto *plot : {tuneRollPlot_, tunePitchPlot_}) {
    plot->setYRange(-30, 30);
    plot->setWindowSeconds(15);
  }
  charts->addWidget(tuneRollPlot_, 1);
  charts->addSpacing(14);
  charts->addWidget(new Separator);
  charts->addSpacing(14);
  charts->addWidget(tunePitchPlot_, 1);
  row->addLayout(charts, 1);
  return page;
}

QWidget *MainWindow::buildEventsDrawer() {
  auto *drawer = new QWidget;
  auto *layout = new QVBoxLayout(drawer);
  layout->setContentsMargins(0, 0, 0, 12);
  layout->setSpacing(0);
  layout->addWidget(new Separator);

  auto *header = new QHBoxLayout;
  header->setContentsMargins(0, 8, 0, 8);
  header->setSpacing(10);
  header->addWidget(heading("Events"));
  logPreview_ = secondaryLabel("");
  logPreview_->setMinimumWidth(0);
  logPreview_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  header->addWidget(logPreview_, 1);
  auto *clearButton = new QPushButton("Clear");
  clearButton->setFlat(true);
  auto *toggleButton = new QPushButton("Hide");
  toggleButton->setFlat(true);
  header->addWidget(clearButton);
  header->addWidget(toggleButton);
  layout->addLayout(header);

  log_ = new EventLog;
  logBody_ = log_;
  log_->setFixedHeight(120);
  layout->addWidget(log_);

  connect(clearButton, &QPushButton::clicked, log_, &EventLog::clear);
  connect(toggleButton, &QPushButton::clicked, this, [this, toggleButton] {
    logBody_->setVisible(!logBody_->isVisible());
    toggleButton->setText(logBody_->isVisible() ? "Hide" : "Show");
    logPreview_->setVisible(!logBody_->isVisible());
  });
  logPreview_->hide();
  return drawer;
}

QLabel *MainWindow::secondaryLabel(const QString &text, qreal pointSize) {
  auto *label = new QLabel(text);
  label->setFont(theme::font(pointSize));
  secondaryLabels_.append(label);
  return label;
}

void MainWindow::wireUp() {
  plots_ = {attitudePlot_, ratesPlot_, batteryPlot_, tuneRollPlot_,
            tunePitchPlot_};

  connect(toolbar_, &Toolbar::connectRequested, this, &MainWindow::connectTo);
  connect(toolbar_, &Toolbar::disconnectRequested, this,
          &MainWindow::disconnectLink);
  connect(toolbar_, &Toolbar::recordToggled, this, &MainWindow::setRecording);
  connect(toolbar_, &Toolbar::pageRequested, pages_,
          &QStackedWidget::setCurrentIndex);

  connect(sim_, &SimulatedAircraft::telemetry, this, &MainWindow::onTelemetry);
  connect(serial_, &SerialLink::telemetry, this, &MainWindow::onTelemetry);
  connect(serial_, &SerialLink::failed, this, [this](const QString &error) {
    log_->add(Severity::Crit,
              QString("%1 disconnected: %2").arg(linkName_, error));
    disconnectLink();
  });
  connect(sim_, &SimulatedAircraft::gainsReported, tuning_,
          &TuningPanel::setReportedGains);
  connect(sim_, &SimulatedAircraft::reverseReported, tuning_,
          &TuningPanel::setReportedReverse);
  connect(sim_, &SimulatedAircraft::commandResult, this,
          &MainWindow::onCommandResult);
  connect(events_, &EventDetector::detected, log_, &EventLog::add);
  connect(log_, &EventLog::added, this, [this](Severity, const QString &text) {
    logPreview_->setText(text);
  });

  connect(serial_, &SerialLink::gainsReported, tuning_,
          &TuningPanel::setReportedGains);
  connect(serial_, &SerialLink::reverseReported, tuning_,
          &TuningPanel::setReportedReverse);
  connect(serial_, &SerialLink::commandResult, this,
          &MainWindow::onCommandResult);

  connect(commands_, &CommandPanel::armRequested, this,
          &MainWindow::requestArm);
  connect(commands_, &CommandPanel::disarmRequested, this,
          &MainWindow::requestDisarm);
  connect(commands_, &CommandPanel::modeRequested, this,
          &MainWindow::requestMode);

  connect(pilot_, &PilotInput::armRequested, this, &MainWindow::requestArm);
  connect(pilot_, &PilotInput::disarmRequested, this,
          &MainWindow::requestDisarm);
  connect(pilot_, &PilotInput::modeRequested, this, &MainWindow::requestMode);
  connect(pilot_, &PilotInput::armBlocked, this, [this](const QString &reason) {
    commands_->setCommandStatus("Arm: " + reason, theme::Level::Warn);
    log_->add(Severity::Warn, "Arm not sent: " + reason);
  });
  connect(pilot_, &PilotInput::sticksChanged, this, [this](const Sticks &s) {
    if (sim_->isRunning())
      sim_->setSticks(s);
    else if (serial_->isOpen())
      serial_->setSticks(s);
  });
  connect(gamepad_, &Gamepad::connectionChanged, this,
          [this](bool connected, const QString &name) {
            if (connected) {
              log_->add(Severity::Info, name + " connected");
            } else {
              const bool armed = connected_ && last_ && isArmed(last_->state);
              log_->add(armed ? Severity::Crit : Severity::Warn,
                        armed ? "Controller disconnected while armed: the "
                                "aircraft levels off and cuts throttle"
                              : "Controller disconnected");
            }
          });
  connect(tuning_, &TuningPanel::applyRequested, this,
          [this](const PidGains &gains) {
            sendCommand("Set gains", [this, gains] {
              sim_->isRunning() ? sim_->setGains(gains)
                                : serial_->setGains(gains);
            });
          });
  connect(tuning_, &TuningPanel::reverseRequested, this, [this](uint8_t reverse) {
    sendCommand(kReverseCommand, [this, reverse] {
      sim_->isRunning() ? sim_->setReverse(reverse) : serial_->setReverse(reverse);
    });
  });
  connect(tuning_, &TuningPanel::saveRequested, this, [this] {
    sendCommand("Save to flash", [this] {
      sim_->isRunning() ? sim_->saveGains() : serial_->saveGains();
    });
  });

  connect(commandTimeout_, &QTimer::timeout, this,
          &MainWindow::onCommandTimeout);
  connect(refreshTimer_, &QTimer::timeout, this, &MainWindow::refresh);
  connect(pauseButton_, &QPushButton::toggled, this,
          &MainWindow::setChartsPaused);
  connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this,
          &MainWindow::applyTheme);
  buildMenus();
}

void MainWindow::buildMenus() {
  QMenu *view = menuBar()->addMenu("View");
  const char *pageNames[] = {"Telemetry", "Tuning"};
  for (int i = 0; i < 2; ++i) {
    view->addAction(pageNames[i],
                    QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_1 + i)), this,
                    [this, i] {
                      pages_->setCurrentIndex(i);
                      toolbar_->setPage(i);
                    });
  }
  view->addSeparator();
  QAction *pause = view->addAction("Pause Charts", QKeySequence(Qt::Key_P));
  pause->setCheckable(true);
  connect(pause, &QAction::toggled, pauseButton_, &QPushButton::setChecked);
  connect(pauseButton_, &QPushButton::toggled, pause, &QAction::setChecked);
  view->addSeparator();

  QMenu *appearance = view->addMenu("Appearance");
  auto *group = new QActionGroup(appearance);
  const auto saved = static_cast<theme::Appearance>(
      QSettings().value("appearance", 0).toInt());
  const std::pair<const char *, theme::Appearance> choices[] = {
      {"Follow System", theme::Appearance::System},
      {"Light", theme::Appearance::Light},
      {"Dark", theme::Appearance::Dark}};
  for (const auto &[name, value] : choices) {
    QAction *action = appearance->addAction(name);
    action->setCheckable(true);
    action->setChecked(value == saved);
    group->addAction(action);
    connect(action, &QAction::triggered, this, [this, value] {
      QSettings().setValue("appearance", int(value));
      theme::setAppearance(value);
      applyTheme(); // colorSchemeChanged doesn't fire on every platform
    });
  }
  theme::setAppearance(saved);
}

void MainWindow::applyTheme() {
  QApplication::setPalette(theme::palette());
  native::setGlassTint(theme::isDark()
                           ? theme::withAlpha(theme::colors().mantle, 110)
                           : theme::withAlpha(theme::colors().base, 70));
  for (auto *label : secondaryLabels_) {
    QPalette p = label->palette();
    p.setColor(QPalette::WindowText, theme::secondaryLabel());
    label->setPalette(p);
  }
  toolbar_->refreshColors();
  commands_->refreshColors();
  tuning_->refreshColors();
  log_->refreshColors();
  for (auto *widget : findChildren<QWidget *>())
    widget->update();
}

// --- Connection ---

void MainWindow::connectTo(const QString &port) {
  resetSession();
  if (port == Toolbar::kSimulatorPort) {
    sim_->start();
  } else if (!serial_->open(port)) {
    log_->add(Severity::Crit, QString("Couldn't open %1: %2")
                                  .arg(port, serial_->errorString()));
    return;
  }

  linkName_ = port;
  connected_ = true;
  toolbar_->setConnected(true);
  log_->add(Severity::Info, "Connected to " + port);
}

void MainWindow::disconnectLink() {
  sim_->stop();
  serial_->close();
  setRecording(false);
  connected_ = false;
  pendingCommand_.clear();
  commandTimeout_->stop();
  toolbar_->setConnected(false);
  log_->add(Severity::Info, "Disconnected");
  refresh();
}

void MainWindow::resetSession() {
  last_.reset();
  linkStats_.reset();
  events_->reset();
  flightMs_ = 0;
  pendingCommand_.clear();
  commandTimeout_->stop();
  commands_->setCommandStatus("", theme::Level::Off);
  for (auto *plot : plots_)
    plot->clear();
}

// --- Telemetry ---

void MainWindow::onTelemetry(const TelemetrySample &s) {
  if (last_ && isFlying(s.state) && isFlying(last_->state))
    flightMs_ += s.receivedMs - last_->receivedMs;

  linkStats_.onPacket(s.seq, s.receivedMs);
  events_->onSample(s);
  recorder_.write(s);

  const qint64 t = s.receivedMs;
  attitudePlot_->append(kRoll, t, s.roll);
  attitudePlot_->append(kRollTarget, t, s.rollTarget);
  attitudePlot_->append(kPitch, t, s.pitch);
  attitudePlot_->append(kPitchTarget, t, s.pitchTarget);
  ratesPlot_->append(kRollRate, t, s.gyroX);
  ratesPlot_->append(kPitchRate, t, s.gyroY);
  ratesPlot_->append(kYawRate, t, s.gyroZ);
  batteryPlot_->append(0, t, s.batteryV);
  tuneRollPlot_->append(kActual, t, s.roll);
  tuneRollPlot_->append(kTarget, t, s.rollTarget);
  tunePitchPlot_->append(kActual, t, s.pitch);
  tunePitchPlot_->append(kTarget, t, s.pitchTarget);

  last_ = s;
}

void MainWindow::refresh() {
  const qint64 now = monotonicMs();
  const qint64 age = connected_ && last_ ? now - last_->receivedMs : -1;

  LinkHealth health = LinkHealth::Disconnected;
  if (connected_ && !last_)
    health = LinkHealth::Waiting;
  else if (connected_)
    health = age < limits::kStaleMs  ? LinkHealth::Live
             : age < limits::kLostMs ? LinkHealth::Stale
                                     : LinkHealth::Lost;
  const bool live = health == LinkHealth::Live;
  const std::optional<FlightState> state =
      connected_ && last_ ? std::optional(last_->state) : std::nullopt;

  if (recorder_.isRecording())
    toolbar_->setRecording(true, now - recordStartMs_);

  if (last_) {
    horizon_->setAttitude(last_->roll, last_->pitch);
    outputs_->setOutputs(last_->elevator, last_->aileronL, last_->aileronR,
                         last_->rudder, last_->throttle);
  }
  horizon_->setDataAge(age);
  outputs_->setActive(live && last_->hasOutputs);
  commands_->setLinkLive(live);
  commands_->setFlightState(state);
  tuning_->setLinkLive(live);
  if (connected_)
    events_->onLinkAge(age);

  if (now - lastTextMs_ >= kTextRefreshMs) {
    lastTextMs_ = now;
    updateReadouts(now, age, health);
    updateAlert(age, health);
    updateController(health);
  }
  for (auto *plot : plots_)
    plot->tick();
}

void MainWindow::updateReadouts(qint64 now, qint64 ageMs, LinkHealth health) {
  using theme::Level;
  const TelemetrySample *s = connected_ && last_ ? &*last_ : nullptr;
  ReadoutList &r = *readouts_;

  switch (health) {
  case LinkHealth::Disconnected:
    r.setValue(rowLink_, "Offline", Level::Off, true);
    toolbar_->setSubtitle("Not connected", Level::Off);
    break;
  case LinkHealth::Waiting:
    r.setValue(rowLink_, "Waiting", Level::Warn, true);
    toolbar_->setSubtitle(linkName_ + " · Waiting for telemetry", Level::Off);
    break;
  case LinkHealth::Live:
    r.setValue(rowLink_, "Live", Level::Ok, true);
    toolbar_->setSubtitle(linkName_ + " · Live", Level::Off);
    break;
  case LinkHealth::Stale:
    r.setValue(rowLink_, "Delayed", Level::Warn, true);
    toolbar_->setSubtitle(linkName_ + " · Telemetry delayed", Level::Warn);
    break;
  case LinkHealth::Lost:
    r.setValue(rowLink_, "Lost", Level::Crit, true);
    toolbar_->setSubtitle(linkName_ + " · Link lost", Level::Crit);
    break;
  }

  if (s) {
    Level modeLevel = Level::Off;
    if (isFailsafe(s->state))
      modeLevel = Level::Crit;
    else if (s->state == FlightState::Boot ||
             s->state == FlightState::Calibrating)
      modeLevel = Level::Warn;
    r.setValue(rowMode_, titleCase(s->state), modeLevel);
    r.setValue(rowMotor_, isArmed(s->state) ? "Armed" : "Disarmed",
               isArmed(s->state) ? Level::Crit : Level::Ok, true);

    const float cell = s->batteryV / limits::kCells;
    const double charge = std::clamp(
        (cell - limits::kCellCritV) / (limits::kCellFullV - limits::kCellCritV),
        0.0f, 1.0f);
    const Level batteryLevel = cell < limits::kCellCritV   ? Level::Crit
                               : cell < limits::kCellWarnV ? Level::Warn
                                                           : Level::Off;
    if (std::isnan(s->batteryV)) {
      r.setValue(rowBattery_, "–");
      r.setValue(rowCell_, "–");
    } else {
      r.setValue(rowBattery_, QString("%1 V").arg(s->batteryV, 0, 'f', 2),
                 batteryLevel);
      r.setValue(rowCell_,
                 QString("%1 V · %2 %")
                     .arg(cell, 0, 'f', 2)
                     .arg(qRound(charge * 100)),
                 batteryLevel);
    }
    if (s->hasOutputs)
      r.setValue(rowThrottle_, QString("%1 %").arg(std::clamp(
                                   (s->throttle - 1000) / 10, 0, 100)));
    else
      r.setValue(rowThrottle_, "–");
    if (s->loopHz > 0)
      r.setValue(rowLoop_, QString("%1 Hz").arg(s->loopHz),
                 s->loopHz < 95 ? Level::Warn : Level::Off);
    else
      r.setValue(rowLoop_, "–");
  } else {
    for (int row : {rowMode_, rowBattery_, rowCell_, rowThrottle_, rowLoop_})
      r.setValue(row, "–");
    r.setValue(rowMotor_, "–");
  }

  if (connected_) {
    const double loss = linkStats_.lossPercent();
    r.setValue(rowPackets_,
               QString("%1/s").arg(linkStats_.packetRate(now), 0, 'f', 0));
    r.setValue(rowLoss_, QString("%1 %").arg(loss, 0, 'f', 1),
               loss > 20  ? Level::Crit
               : loss > 5 ? Level::Warn
                          : Level::Off);
    r.setValue(rowFlightTime_, minutesSeconds(flightMs_));
    const int uplink = s ? s->uplinkQuality : -1;
    if (uplink >= 0)
      r.setValue(rowUplink_, QString("%1 %").arg(uplink),
                 uplink < 50   ? Level::Crit
                 : uplink < 80 ? Level::Warn
                               : Level::Off);
    else
      r.setValue(rowUplink_, "–");
  } else {
    for (int row : {rowPackets_, rowLoss_, rowUplink_, rowFlightTime_})
      r.setValue(row, "–");
  }

  if (ageMs >= 0)
    r.setValue(rowAge_, duration(ageMs),
               ageMs >= limits::kLostMs    ? Level::Crit
               : ageMs >= limits::kStaleMs ? Level::Warn
                                           : Level::Off);
  else
    r.setValue(rowAge_, "–");
}

void MainWindow::updateAlert(qint64 ageMs, LinkHealth health) {
  using theme::Level;
  if (!connected_ || !last_) {
    alert_->clear();
    return;
  }
  const float cell = last_->batteryV / limits::kCells;
  const QString ago = QString("Last packet %1 ago.").arg(duration(ageMs));

  if (health == LinkHealth::Lost)
    alert_->showAlert(Level::Crit, "Telemetry link lost", ago);
  else if (isFailsafe(last_->state))
    alert_->showAlert(Level::Crit, "Aircraft in failsafe",
                      titleCase(last_->state) + ".");
  else if (cell < limits::kCellCritV)
    alert_->showAlert(Level::Crit, "Battery critical",
                      QString("%1 V per cell. Land now.").arg(cell, 0, 'f', 2));
  else if (health == LinkHealth::Stale)
    alert_->showAlert(Level::Warn, "Telemetry delayed", ago);
  else if (cell < limits::kCellWarnV)
    alert_->showAlert(Level::Warn, "Battery low",
                      QString("%1 V per cell.").arg(cell, 0, 'f', 2));
  else
    alert_->clear();
}

// --- Commands ---

void MainWindow::requestArm() {
  sendCommand("Arm", [this] { sim_->isRunning() ? sim_->arm() : serial_->arm(); });
}

void MainWindow::requestDisarm() {
  sendCommand("Disarm",
              [this] { sim_->isRunning() ? sim_->disarm() : serial_->disarm(); });
}

void MainWindow::requestMode(FlightState mode) {
  sendCommand(mode == FlightState::Manual ? "Manual" : "Stabilize", [this, mode] {
    sim_->isRunning() ? sim_->setMode(mode) : serial_->setMode(mode);
  });
}

void MainWindow::updateController(LinkHealth health) {
  using theme::Level;
  const bool active = pilot_->active();
  readouts_->setValue(rowController_, active ? gamepad_->name() : "None",
                      active ? Level::Ok : Level::Off, true);

  QColor light(40, 40, 40);
  if (connected_ && last_) {
    const FlightState state = last_->state;
    if (health == LinkHealth::Lost || health == LinkHealth::Stale ||
        isFailsafe(state))
      light = QColor(255, 0, 0);
    else if (isFlying(state))
      light = QColor(0, 90, 255);
    else if (isArmed(state))
      light = QColor(255, 140, 0);
    else
      light = QColor(0, 200, 60);
  }
  gamepad_->setLight(light);
}

void MainWindow::sendCommand(const QString &name,
                             const std::function<void()> &send) {
  if (!pendingCommand_.isEmpty()) {
    log_->add(Severity::Warn,
              QString("%1 not sent: still waiting for a reply to %2")
                  .arg(name, pendingCommand_));
    return;
  }
  pendingCommand_ = name;
  commands_->setCommandStatus(
      QString("%1: waiting for the aircraft…").arg(name), theme::Level::Off);
  log_->add(Severity::Info, "Sent " + name);
  commandTimeout_->start(kCommandTimeoutMs);
  send();
}

void MainWindow::onCommandResult(const QString &command, bool accepted,
                                 const QString &rejection) {
  if (command != pendingCommand_)
    return; // a late reply to a command that already timed out
  commandTimeout_->stop();
  pendingCommand_.clear();
  if (!accepted && command == kReverseCommand)
    tuning_->revertReverse();

  if (accepted) {
    commands_->setCommandStatus(command + ": done", theme::Level::Off);
    log_->add(Severity::Info, command + " accepted");
  } else {
    commands_->setCommandStatus(
        QString("%1 refused: %2").arg(command, rejection), theme::Level::Crit);
    log_->add(Severity::Warn,
              QString("%1 refused: %2").arg(command, rejection));
  }
}

void MainWindow::onCommandTimeout() {
  if (pendingCommand_ == kReverseCommand)
    tuning_->revertReverse();
  commands_->setCommandStatus(pendingCommand_ +
                                  ": no reply. It may not have arrived.",
                              theme::Level::Crit);
  log_->add(Severity::Crit, QString("%1: no reply within %2 s")
                                .arg(pendingCommand_)
                                .arg(kCommandTimeoutMs / 1000.0));
  pendingCommand_.clear();
}

// --- Recording / charts ---

void MainWindow::setRecording(bool record) {
  if (record == recorder_.isRecording())
    return;

  if (!record) {
    const QString path = recorder_.path();
    const qint64 count = recorder_.sampleCount();
    recorder_.stop();
    toolbar_->setRecording(false);
    log_->add(Severity::Info,
              QString("Saved %1 samples to %2").arg(count).arg(path));
    return;
  }

  const QString dir =
      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
      "/Purrgasus/logs";
  if (!recorder_.start(dir)) {
    toolbar_->setRecording(false);
    log_->add(Severity::Crit,
              "Couldn't start recording: " + recorder_.errorString());
    return;
  }
  recordStartMs_ = monotonicMs();
  toolbar_->setRecording(true, 0);
  log_->add(Severity::Info, "Recording to " + recorder_.path());
}

void MainWindow::setChartsPaused(bool paused) {
  pauseButton_->setText(paused ? "Resume" : "Pause");
  for (auto *plot : plots_)
    plot->setPaused(paused);
}

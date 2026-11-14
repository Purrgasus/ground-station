#include "widgets/EventLog.hpp"

#include <QPlainTextEdit>
#include <QScrollBar>
#include <QVBoxLayout>

#include "Theme.hpp"

namespace {
constexpr std::size_t kMaxEntries = 1000;
} // namespace

EventLog::EventLog(QWidget *parent) : QWidget(parent) {
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);

  view_ = new QPlainTextEdit(this);
  view_->setReadOnly(true);
  view_->setMaximumBlockCount(int(kMaxEntries));
  view_->setFont(theme::numeric(12));
  view_->setFrameShape(QFrame::NoFrame);
  view_->viewport()->setAutoFillBackground(false);
  view_->setAttribute(Qt::WA_TranslucentBackground);
  layout->addWidget(view_);
}

QString EventLog::html(const Entry &e) const {
  QString prefix;
  theme::Level level = theme::Level::Info;
  if (e.severity == Severity::Warn) {
    prefix = "Warning: ";
    level = theme::Level::Warn;
  } else if (e.severity == Severity::Crit) {
    prefix = "Critical: ";
    level = theme::Level::Crit;
  }
  const QString textColor = e.severity == Severity::Info
                                ? theme::label().name()
                                : theme::levelTextColor(level).name();
  return QString("<span style=\"color:%1\">%2</span>&nbsp;&nbsp;&nbsp;"
                 "<span style=\"color:%3\">%4%5</span>")
      .arg(theme::tertiaryLabel().name(), e.time.toString("HH:mm:ss"),
           textColor, prefix, e.text.toHtmlEscaped());
}

void EventLog::add(Severity severity, const QString &text) {
  entries_.push_back({QTime::currentTime(), severity, text});
  if (entries_.size() > kMaxEntries)
    entries_.erase(entries_.begin());

  // Follow new entries, unless the user has scrolled up to read older ones
  QScrollBar *bar = view_->verticalScrollBar();
  const bool atBottom = bar->value() >= bar->maximum() - 4;
  view_->appendHtml(html(entries_.back()));
  if (atBottom)
    bar->setValue(bar->maximum());
  emit added(severity, text);
}

void EventLog::clear() {
  entries_.clear();
  view_->clear();
}

void EventLog::refreshColors() {
  view_->clear();
  for (const Entry &e : entries_)
    view_->appendHtml(html(e));
  view_->verticalScrollBar()->setValue(view_->verticalScrollBar()->maximum());
}

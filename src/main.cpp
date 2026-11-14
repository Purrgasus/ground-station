#include <QApplication>

#include "MainWindow.hpp"
#include "Theme.hpp"

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  QApplication::setApplicationName("Purrgasus");
  QApplication::setOrganizationName("Purrgasus");

#ifdef Q_OS_MACOS
  app.setStyle("macos"); // real AppKit controls
#else
  app.setStyle("Fusion");
#endif
  app.setPalette(theme::palette());

  MainWindow window;
  window.show();

  return app.exec();
}

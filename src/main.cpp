#include "main_window.h"
#include "weather_icons.h"
#include "weather_types.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QPixmap>
#include <QSystemTrayIcon>
#include <QTextStream>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Fairweather");
    app.setApplicationVersion(fw::kAppVersion);
    app.setOrganizationName("Fairweather");

    QCommandLineParser parser;
    parser.setApplicationDescription("Fairweather — Native Desktop Weather Client");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption minimizedOpt({"m", "minimized"}, "Start minimized to the system tray.");
    QCommandLineOption tabOpt("tab", "Open directly to a specific tab index (0..7).", "index");
    QCommandLineOption mapViewOpt("map-view", "Initial interactive map view: local or us.", "mode");
    QCommandLineOption exportIconsOpt("export-icons", "Export standard hicolor PNG app icons into <dir> and exit.", "dir");
    parser.addOption(minimizedOpt);
    parser.addOption(tabOpt);
    parser.addOption(mapViewOpt);
    parser.addOption(exportIconsOpt);
    parser.process(app);

    if (parser.isSet(exportIconsOpt)) {
        QString baseDir = parser.value(exportIconsOpt);
        const int sizes[] = {16, 24, 32, 48, 64, 128, 256, 512};
        for (int sz : sizes) {
            QString sub = QString("%1/%2x%2/apps").arg(baseDir).arg(sz);
            QDir().mkpath(sub);
            QPixmap pm = fw::renderAppIcon(sz).pixmap(sz, sz);
            if (!pm.save(sub + "/fairweather.png", "PNG")) {
                QTextStream(stderr) << "Failed to write icon size " << sz << "\n";
                return 1;
            }
        }
        return 0;
    }

    fw::MainWindow window;
    if (parser.isSet(tabOpt)) {
        bool ok = false;
        int idx = parser.value(tabOpt).toInt(&ok);
        if (ok) window.selectTab(idx);
    }
    if (parser.value(mapViewOpt) == "us") {
        window.showUsMapOverview();
    }
    if (!QSystemTrayIcon::isSystemTrayAvailable() || !(parser.isSet(minimizedOpt) || window.shouldStartMinimized())) {
        window.show();
    }

    return app.exec();
}

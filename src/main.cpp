#include "main_window.h"
#include "weather_types.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTextStream>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Fairweather");
    app.setApplicationVersion(fw::kAppVersion);
    app.setOrganizationName("Fairweather");

    QCommandLineParser parser;
    parser.setApplicationDescription("Fairweather — Native Linux Desktop Weather Client");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption minimizedOpt({"m", "minimized"}, "Start minimized to the system tray.");
    parser.addOption(minimizedOpt);
    parser.process(app);

    fw::MainWindow window;
    if (!(parser.isSet(minimizedOpt) || window.shouldStartMinimized())) {
        window.show();
    }

    return app.exec();
}

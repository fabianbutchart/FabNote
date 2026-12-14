#include "viewport.hpp"
#include "backend.hpp"
#include "probe.hpp"
#include "samples.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QSurfaceFormat>
#include <exception>
#include <utility>

int main(int argc, char **argv) {
    const QApplication app(argc, argv);
    QApplication::setApplicationName("FabNote");
    auto names = backendNames();
    QCommandLineParser options;
    options.addHelpOption();
    options.addOption({"backend", "Prefer " + names.join(" or "), "name", names.first()});
    options.addOption({"opaque", "Disable Wayland translucency"});
    options.addOption({"force-failure", "Simulate render failure after the first frame"});
    options.addOption({"smoke", "Exit after submitting a resized frame"});
    options.addOption({"check-samples", "Test GFM and MicroTeX without a window"});
    options.addOption({"check-shaders", "Validate embedded shader packages without a window"});
    options.process(app);
    if (options.isSet("check-shaders")) {
        return Viewport::checkShaders() ? 0 : 1;
    }
    const auto preferred = options.value("backend");
    if (!names.removeOne(preferred)) {
        qCritical() << "Unsupported backend" << preferred;
        return 1;
    }
    names.prepend(preferred);

    bool translucent = false;
#ifdef Q_OS_LINUX
    if (!options.isSet("check-samples") && !QApplication::platformName().startsWith("wayland")) {
        qCritical() << "Launch with QT_QPA_PLATFORM=wayland";
        return 1;
    }
    translucent = !options.isSet("opaque") && QApplication::platformName().startsWith("wayland");
    if (translucent) {
        auto format = QSurfaceFormat::defaultFormat();
        format.setAlphaBufferSize(8);
        QSurfaceFormat::setDefaultFormat(format);
    }
#endif

    if (!checkGfm()) {
        qCritical() << "GFM table parse failed";
        return 1;
    }
    QImage equation;
    try {
        equation = renderEquation();
    } catch (const std::exception &error) {
        qCritical() << "MicroTeX error" << error.what();
        return 1;
    }
    if (equation.isNull()) {
        qCritical() << "MicroTeX rendering failed";
        return 1;
    }
    qInfo() << "GFM table parsed, MicroTeX rendered" << equation.size();
    if (options.isSet("check-samples")) {
        return 0;
    }
    return runProbe(equation, std::move(names), translucent, options.isSet("force-failure"),
                    options.isSet("smoke"));
}

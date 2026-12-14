#include "probe.hpp"
#include "backend.hpp"
#include "probe_window.hpp"

#include <QApplication>
#include <QPointer>
#include <QTimer>
#include <memory>
#include <utility>

namespace {

class Probe final : public QObject {
public:
    Probe(const QImage &image, QStringList names, bool alpha, bool force, bool test)
        : equation(image), remaining(std::move(names)), translucent(alpha), inject(force),
          smoke(test) {}

    void next() {
        window.reset();
        while (!remaining.isEmpty()) {
            const auto name = remaining.takeFirst();
            const auto backend = probeBackend(name);
            if (!backend) {
                qWarning() << "Probe failed for" << name;
                if (smoke) {
                    QApplication::exit(1);
                    return;
                }
                continue;
            }
            qInfo() << "Selected" << name << qApp->platformName() << "translucent" << translucent;
            window = std::make_unique<ProbeWindow>(*backend, translucent, equation);
            window->setWindowTitle("FabNote  /  " + name);
            auto *view = window->viewport();
            connect(view, &Viewport::renderFailed, this, [this, failed = QPointer(view)] {
                if (failed && window && window->viewport() == failed) {
                    if (smoke && !injected) {
                        qCritical() << "Unexpected render failure";
                        QApplication::exit(1);
                        return;
                    }
                    injected = false;
                    qWarning() << "Render failed, recreating window";
                    next();
                }
            }, Qt::QueuedConnection);
            if (inject) {
                connect(view, &Viewport::frameSubmitted, view, [this, view] {
                    inject = false;
                    injected = true;
                    qInfo() << "Injecting render failure";
                    emit view->renderFailed();
                }, Qt::SingleShotConnection);
            } else if (smoke) {
                connect(view, &Viewport::frameSubmitted, view, [this, view, first = QSize()](QSize size) mutable {
                    if (!smoke || size.isEmpty() || first == size) {
                        return;
                    }
                    if (!view->checkTriangle()) {
                        QApplication::exit(1);
                        return;
                    }
                    if (first.isEmpty()) {
                        first = size;
                        window->resize(910, 550);
                    } else {
                        qInfo() << "Resized frame" << first << "to" << size;
                        smoke = false;
                        QApplication::exit(0);
                    }
                }, Qt::QueuedConnection);
            }
            window->show();
            return;
        }
        qCritical() << "No usable backend remaining";
        QApplication::exit(1);
    }

private:
    QImage equation;
    QStringList remaining;
    bool translucent;
    bool inject;
    bool smoke;
    bool injected = false;
    std::unique_ptr<ProbeWindow> window;
};

}

int runProbe(const QImage &equation, QStringList backends, bool translucent,
             bool forceFailure, bool smoke) {
    Probe probe(equation, std::move(backends), translucent, forceFailure, smoke);
    QTimer::singleShot(0, &probe, &Probe::next);
    if (smoke) {
        QTimer::singleShot(15000, &probe, [] {
            qCritical() << "Timed out waiting for a resized frame";
            QApplication::exit(1);
        });
    }
    return QApplication::exec();
}

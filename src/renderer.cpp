#include "renderer.hpp"

#include <QApplication>
#include <QLabel>
#include <QOffscreenSurface>
#include <QPainter>
#include <QPointer>
#include <QRhiWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <rhi/qrhi_platform.h>
#include <memory>

using Api = QRhiWidget::Api;

#ifdef Q_OS_WIN
QStringList backendNames() {
    return {"d3d11", "d3d12"};
}

static bool available(Api api) {
    QRhiD3D11InitParams d11;
    QRhiD3D12InitParams d12;
    return api == Api::Direct3D11 ? QRhi::probe(QRhi::D3D11, &d11)
                                 : QRhi::probe(QRhi::D3D12, &d12);
}
#else
QStringList backendNames() {
    return {"vulkan", "opengl"};
}

static bool available(Api api) {
    if (api == Api::Vulkan) {
        QVulkanInstance instance;
        instance.setExtensions(QRhiVulkanInitParams::preferredInstanceExtensions());
        if (!instance.create()) {
            return false;
        }
        QRhiVulkanInitParams params;
        params.inst = &instance;
        return QRhi::probe(QRhi::Vulkan, &params);
    }
    QRhiGles2InitParams params;
    std::unique_ptr<QOffscreenSurface> surface(QRhiGles2InitParams::newFallbackSurface());
    params.fallbackSurface = surface.get();
    return surface && surface->isValid() && QRhi::probe(QRhi::OpenGLES2, &params);
}
#endif

class Viewport final : public QRhiWidget {
public:
    Viewport(Api api, bool translucent, QWidget *parent) : QRhiWidget(parent) {
        setApi(api);
        const float alpha = translucent ? 0.83f : 1.0f;
        clear = QColor::fromRgbF(0.08f * alpha, 0.10f * alpha, 0.15f * alpha, alpha);
    }

    QSize lastFrame;

private:
    QColor clear;

    void render(QRhiCommandBuffer *commands) override {
        if (lastFrame.isEmpty()) {
            qInfo() << "Rendering with" << rhi()->backendName() << rhi()->driverInfo().deviceName
                    << "surface alpha bits" << window()->windowHandle()->format().alphaBufferSize();
        }
        lastFrame = renderTarget()->pixelSize();
        commands->beginPass(renderTarget(), clear, {1.0f, 0});
        commands->endPass();
    }
};

class ProbeWindow final : public QWidget {
public:
    ProbeWindow(Api api, bool translucent, const QImage &image) {
        if (translucent) {
            setAttribute(Qt::WA_TranslucentBackground);
        }
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        viewport = new Viewport(api, translucent, this);
        layout->addWidget(viewport);

        auto *overlay = new QVBoxLayout(viewport);
        overlay->setAlignment(Qt::AlignCenter);
        auto *formula = new QLabel(viewport);
        formula->setPixmap(QPixmap::fromImage(image));
        formula->setAlignment(Qt::AlignCenter);
        overlay->addWidget(formula);
        auto *status = new QLabel("GFM table parsed   /   MicroTeX rendered", viewport);
        status->setAlignment(Qt::AlignCenter);
        status->setStyleSheet("color: #cad9fa; background: rgba(42, 60, 92, 210);"
                              "padding: 8px 16px; border-radius: 8px;");
        overlay->addWidget(status);
        resize(760, 460);
    }

    Viewport *viewport;

private:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(rect(), testAttribute(Qt::WA_TranslucentBackground)
                                     ? Qt::transparent : QColor(20, 26, 38));
    }
};

class Probe final : public QObject {
public:
    Probe(const QImage &image, QStringList names, bool alpha, bool force, bool test)
        : equation(image), remaining(names), translucent(alpha), inject(force), smoke(test) {}

    void next() {
        window.reset();
        while (!remaining.isEmpty()) {
            const auto name = remaining.takeFirst();
#ifdef Q_OS_WIN
            const auto api = name == "d3d11" ? Api::Direct3D11 : Api::Direct3D12;
#else
            const auto api = name == "vulkan" ? Api::Vulkan : Api::OpenGL;
#endif
            if (!available(api)) {
                qWarning() << "Probe failed for" << name;
                if (smoke) {
                    QApplication::exit(1);
                    return;
                }
                continue;
            }
            qInfo() << "Selected" << name << qApp->platformName() << "translucent" << translucent;
            window = std::make_unique<ProbeWindow>(api, translucent, equation);
            window->setWindowTitle("FabNote  /  " + name);
            auto *view = window->viewport;
            connect(view, &QRhiWidget::renderFailed, this, [this, failed = QPointer(view)] {
                if (failed && window && window->viewport == failed) {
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
                connect(view, &QRhiWidget::frameSubmitted, view, [this, view] {
                    inject = false;
                    injected = true;
                    qInfo() << "Injecting render failure";
                    emit view->renderFailed();
                }, Qt::SingleShotConnection);
            } else if (smoke) {
                connect(view, &QRhiWidget::frameSubmitted, view, [this, view, first = QSize()]() mutable {
                    if (first.isEmpty()) {
                        first = view->lastFrame;
                        window->resize(910, 550);
                    } else if (!view->lastFrame.isEmpty() && first != view->lastFrame) {
                        qInfo() << "Resized frame" << first << "to" << view->lastFrame;
                        view->disconnect(view);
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

int runProbe(const QImage &equation, QStringList backends, bool translucent,
             bool forceFailure, bool smoke) {
    Probe probe(equation, backends, translucent, forceFailure, smoke);
    QTimer::singleShot(0, &probe, &Probe::next);
    if (smoke) {
        QTimer::singleShot(15000, &probe, [] {
            qCritical() << "Timed out waiting for a resized frame";
            QApplication::exit(1);
        });
    }
    return QApplication::exec();
}

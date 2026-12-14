#include "viewport.hpp"

#include <QRhiWidget>
#include <QVBoxLayout>
#include <QWindow>
#include <rhi/qrhi.h>

namespace {

class Surface final : public QRhiWidget {
public:
    Surface(Backend backend, bool translucent, QWidget *parent) : QRhiWidget(parent) {
        switch (backend) {
        case Backend::Vulkan: setApi(Api::Vulkan); break;
        case Backend::OpenGL: setApi(Api::OpenGL); break;
        case Backend::Direct3D11: setApi(Api::Direct3D11); break;
        case Backend::Direct3D12: setApi(Api::Direct3D12); break;
        }
        const float alpha = translucent ? 0.83f : 1.0f;
        clear = QColor::fromRgbF(0.08f * alpha, 0.10f * alpha, 0.15f * alpha, alpha);
    }

    QSize lastFrame;

protected:
    void render(QRhiCommandBuffer *commands) override {
        if (lastFrame.isEmpty()) {
            qInfo() << "Rendering with" << rhi()->backendName() << rhi()->driverInfo().deviceName
                    << "surface alpha bits" << window()->windowHandle()->format().alphaBufferSize();
        }
        lastFrame = renderTarget()->pixelSize();
        commands->beginPass(renderTarget(), clear, {1.0f, 0});
        commands->endPass();
    }

private:
    QColor clear;
};

}

Viewport::Viewport(Backend backend, bool translucent, QWidget *parent) : QWidget(parent) {
    auto *surface = new Surface(backend, translucent, this);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(surface);
    connect(surface, &QRhiWidget::renderFailed, this, &Viewport::renderFailed);
    connect(surface, &QRhiWidget::frameSubmitted, this, [this, surface] {
        emit frameSubmitted(surface->lastFrame);
    });
}

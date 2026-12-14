#include "viewport.hpp"

#include <QFile>
#include <QRhiWidget>
#include <QVBoxLayout>
#include <QWindow>
#include <rhi/qrhi.h>
#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>

namespace {

QShader loadShader(const QString &path, QShader::Stage stage) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qCritical() << path << file.errorString();
        return {};
    }
    auto shader = QShader::fromSerialized(file.readAll());
    if (!shader.isValid() || shader.stage() != stage) {
        qCritical() << "Invalid shader or unexpected stage:" << path;
        return {};
    }
    const auto variants = shader.availableShaders();
    for (const auto source : {QShader::SpirvShader, QShader::GlslShader, QShader::HlslShader}) {
        if (std::ranges::none_of(variants, [source](const QShaderKey &key) {
                return key.source() == source && key.sourceVariant() == QShader::StandardShader;
            })) {
            qCritical() << "Missing shader variant" << source << "in" << path;
            return {};
        }
    }
    return shader;
}

struct Shaders {
    QShader vertex = loadShader(":/fabnote/shaders/probe.vert.qsb", QShader::VertexStage);
    QShader fragment = loadShader(":/fabnote/shaders/probe.frag.qsb", QShader::FragmentStage);

    [[nodiscard]] bool valid() const {
        return vertex.isValid() && fragment.isValid();
    }
};

struct Vertex {
    float x, y;
    float red, green, blue;
};

struct Triangle {
    std::unique_ptr<QRhiBuffer> vertices;
    std::unique_ptr<QRhiShaderResourceBindings> bindings;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline;

    bool create(QRhi &device, QRhiRenderTarget &target, QRhiCommandBuffer &commands) {
        const Shaders shaders;
        if (!shaders.valid()) {
            return false;
        }
        // Keep the probe above the equation on every backend.
        const float up = device.isYUpInNDC() ? 1.0f : -1.0f;
        const std::array data{
            Vertex{.x = -0.7f, .y = 0.9f * up, .red = 1, .green = 0, .blue = 0},
            Vertex{.x = -0.9f, .y = 0.3f * up, .red = 0, .green = 1, .blue = 0},
            Vertex{.x = -0.5f, .y = 0.3f * up, .red = 0, .green = 0, .blue = 1},
        };
        vertices.reset(device.newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(data)));
        bindings.reset(device.newShaderResourceBindings());
        if (!vertices->create() || !bindings->create()) {
            qCritical() << "Failed to create triangle buffer or bindings";
            return false;
        }
        QRhiVertexInputLayout layout;
        layout.setBindings({{sizeof(Vertex)}});
        layout.setAttributes({
            {0, 0, QRhiVertexInputAttribute::Float2, 0},
            {0, 1, QRhiVertexInputAttribute::Float3, offsetof(Vertex, red)},
        });
        pipeline.reset(device.newGraphicsPipeline());
        pipeline->setVertexInputLayout(layout);
        pipeline->setShaderStages({
            {QRhiShaderStage::Vertex, shaders.vertex},
            {QRhiShaderStage::Fragment, shaders.fragment},
        });
        pipeline->setShaderResourceBindings(bindings.get());
        pipeline->setRenderPassDescriptor(target.renderPassDescriptor());
        pipeline->setSampleCount(target.sampleCount());
        QRhiGraphicsPipeline::TargetBlend blend;
        blend.enable = true; // QRhi defaults to One, OneMinusSrcAlpha for both RGB and alpha.
        pipeline->setTargetBlends({blend});
        if (!pipeline->create()) {
            qCritical() << "Failed to create triangle pipeline";
            return false;
        }
        auto *updates = device.nextResourceUpdateBatch();
        updates->uploadStaticBuffer(vertices.get(), data.data());
        commands.resourceUpdate(updates);
        return true;
    }

    void draw(QRhiCommandBuffer &commands, QSize size) const {
        commands.setGraphicsPipeline(pipeline.get());
        commands.setViewport({0, 0, static_cast<float>(size.width()), static_cast<float>(size.height())});
        commands.setShaderResources();
        const QRhiCommandBuffer::VertexInput input(vertices.get(), 0);
        commands.setVertexInput(0, 1, &input);
        commands.draw(3);
    }
};

}

class Viewport::Surface final : public QRhiWidget {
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
    QColor clear;

protected:
    void initialize(QRhiCommandBuffer *commands) override {
        if (failed) {
            return;
        }
        triangle = std::make_unique<Triangle>();
        if (!triangle->create(*rhi(), *renderTarget(), *commands)) {
            failed = true;
            triangle.reset();
            lastFrame = {};
            qCritical() << "Triangle initialization failed on" << rhi()->backendName()
                        << rhi()->driverInfo().deviceName;
            emit renderFailed();
        }
    }

    void releaseResources() override {
        triangle.reset();
        lastFrame = {};
    }

    void render(QRhiCommandBuffer *commands) override {
        if (!triangle) {
            return;
        }
        if (lastFrame.isEmpty()) {
            qInfo() << "Rendering with" << rhi()->backendName() << rhi()->driverInfo().deviceName
                    << "surface alpha bits" << window()->windowHandle()->format().alphaBufferSize();
        }
        lastFrame = renderTarget()->pixelSize();
        commands->beginPass(renderTarget(), clear, {1.0f, 0});
        triangle->draw(*commands, lastFrame);
        commands->endPass();
    }

private:
    std::unique_ptr<Triangle> triangle;
    bool failed = false;
};

bool Viewport::checkShaders() {
    return Shaders{}.valid();
}

bool Viewport::checkTriangle() const {
    const QImage image = surface->grabFramebuffer();
    if (image.isNull()) {
        qCritical() << "Empty triangle readback";
        return false;
    }
    // At the centroid each primary contributes 0.75 / 3 over 25% of the clear.
    const auto pixel = image.pixel(image.width() * 15 / 100, image.height() / 4);
    const auto matches = [](int actual, int background) {
        return qAbs(actual - (64 + (background / 4))) <= 5;
    };
    const auto clear = surface->clear;
    if (!matches(qRed(pixel), clear.red()) || !matches(qGreen(pixel), clear.green())
        || !matches(qBlue(pixel), clear.blue()) || qAbs(qAlpha(pixel) - (191 + (clear.alpha() / 4))) > 3) {
        qCritical() << "Unexpected triangle centroid" << QColor::fromRgba(pixel) << image.size();
        return false;
    }
    return true;
}

Viewport::Viewport(Backend backend, bool translucent, QWidget *parent)
    : QWidget(parent), surface(new Surface(backend, translucent, this)) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(surface);
    connect(surface, &QRhiWidget::renderFailed, this, &Viewport::renderFailed);
    connect(surface, &QRhiWidget::frameSubmitted, this, [this] {
        if (!surface->lastFrame.isEmpty()) {
            emit frameSubmitted(surface->lastFrame);
        }
    });
}

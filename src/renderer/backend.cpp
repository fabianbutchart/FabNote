#include "backend.hpp"

#include <rhi/qrhi_platform.h>
#ifndef Q_OS_WIN
#include <QOffscreenSurface>
#include <memory>
#endif

#ifdef Q_OS_WIN
QStringList backendNames() {
    return {"d3d11", "d3d12"};
}

std::optional<Backend> probeBackend(const QString &name) {
    QRhiD3D11InitParams d11;
    QRhiD3D12InitParams d12;
    if (name == "d3d11" && QRhi::probe(QRhi::D3D11, &d11)) {
        return Backend::Direct3D11;
    }
    if (name == "d3d12" && QRhi::probe(QRhi::D3D12, &d12)) {
        return Backend::Direct3D12;
    }
    return std::nullopt;
}
#else
QStringList backendNames() {
    return {"vulkan", "opengl"};
}

std::optional<Backend> probeBackend(const QString &name) {
    if (name == "vulkan") {
        QVulkanInstance instance;
        instance.setExtensions(QRhiVulkanInitParams::preferredInstanceExtensions());
        QRhiVulkanInitParams params;
        params.inst = &instance;
        if (instance.create() && QRhi::probe(QRhi::Vulkan, &params)) {
            return Backend::Vulkan;
        }
    } else if (name == "opengl") {
        QRhiGles2InitParams params;
        std::unique_ptr<QOffscreenSurface> surface(QRhiGles2InitParams::newFallbackSurface());
        params.fallbackSurface = surface.get();
        if (surface && surface->isValid() && QRhi::probe(QRhi::OpenGLES2, &params)) {
            return Backend::OpenGL;
        }
    }
    return std::nullopt;
}
#endif

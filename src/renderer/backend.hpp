#pragma once

#include <QStringList>
#include <optional>

enum class Backend { Vulkan, OpenGL, Direct3D11, Direct3D12 };

QStringList backendNames();
std::optional<Backend> probeBackend(const QString &name);

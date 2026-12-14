#pragma once

#include "backend.hpp"
#include <QWidget>

class Viewport final : public QWidget {
    Q_OBJECT

public:
    Viewport(Backend backend, bool translucent, QWidget *parent);

    [[nodiscard]] static bool checkShaders();
    [[nodiscard]] bool checkTriangle() const;

signals:
    void frameSubmitted(QSize pixelSize);
    void renderFailed();

private:
    class Surface;
    Surface *surface;
};

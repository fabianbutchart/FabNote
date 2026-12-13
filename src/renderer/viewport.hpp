#pragma once

#include "backend.hpp"
#include <QWidget>

class Viewport final : public QWidget {
    Q_OBJECT

public:
    Viewport(Backend backend, bool translucent, QWidget *parent);

signals:
    void frameSubmitted(QSize pixelSize);
    void renderFailed();
};

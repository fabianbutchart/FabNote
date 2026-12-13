#pragma once

#include "viewport.hpp"

class ProbeWindow final : public QWidget {
public:
    ProbeWindow(Backend backend, bool translucent, const QImage &image);
    Viewport *viewport() const { return view; }

private:
    void paintEvent(QPaintEvent *) override;
    Viewport *view;
};

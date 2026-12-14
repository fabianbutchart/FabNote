#pragma once

#include "viewport.hpp"

class ProbeWindow final : public QWidget {
public:
    ProbeWindow(Backend backend, bool translucent, const QImage &image);
    [[nodiscard]] Viewport *viewport() const { return view; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    Viewport *view;
};

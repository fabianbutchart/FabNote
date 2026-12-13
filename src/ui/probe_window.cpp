#include "probe_window.hpp"

#include <QLabel>
#include <QPainter>
#include <QStackedLayout>
#include <QVBoxLayout>

ProbeWindow::ProbeWindow(Backend backend, bool translucent, const QImage &image) {
    if (translucent) {
        setAttribute(Qt::WA_TranslucentBackground);
    }
    auto *layers = new QStackedLayout(this);
    layers->setStackingMode(QStackedLayout::StackAll);
    view = new Viewport(backend, translucent, this);
    layers->addWidget(view);

    auto *panel = new QWidget(this);
    panel->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto *overlay = new QVBoxLayout(panel);
    overlay->setAlignment(Qt::AlignCenter);
    auto *formula = new QLabel(panel);
    formula->setPixmap(QPixmap::fromImage(image));
    formula->setAlignment(Qt::AlignCenter);
    overlay->addWidget(formula);
    auto *status = new QLabel("GFM table parsed   /   MicroTeX rendered", panel);
    status->setAlignment(Qt::AlignCenter);
    status->setStyleSheet("color: #cad9fa; background: rgba(42, 60, 92, 210);"
                          "padding: 8px 16px; border-radius: 8px;");
    overlay->addWidget(status);
    layers->addWidget(panel);
    layers->setCurrentWidget(panel);
    resize(760, 460);
}

void ProbeWindow::paintEvent(QPaintEvent *) {
    QPainter painter(this);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), testAttribute(Qt::WA_TranslucentBackground)
                                 ? Qt::transparent : QColor(20, 26, 38));
}

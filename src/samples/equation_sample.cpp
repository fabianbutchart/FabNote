#include "samples.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QXmlStreamReader>
#include <latex.h>
#include <platform/qt/graphic_qt.h>
#include <memory>

QImage renderEquation() {
    const auto path = QCoreApplication::applicationDirPath() + "/res";
    QFile xml(path + "/greek/language_greek.xml");
    if (!QFileInfo::exists(path + "/.clatexmath-res_root")
        || !QFileInfo::exists(path + "/fonts/latin/cmr10.ttf")
        || !xml.open(QIODevice::ReadOnly)) {
        qCritical() << "Missing MicroTeX resources in" << path;
        return {};
    }
    QXmlStreamReader reader(&xml);
    while (!reader.atEnd()) {
        reader.readNext();
    }
    if (reader.hasError()) {
        qCritical() << reader.errorString();
        return {};
    }

    tex::LaTeX::init(path.toStdString());
    const auto release = qScopeGuard([] { tex::LaTeX::release(); });
    std::unique_ptr<tex::TeXRender> equation(
        tex::LaTeX::parse(LR"(\int_0^1 x^2\,dx = \frac{1}{3})", 480, 36, 8, 0xffeef3ff));
    if (!equation || equation->getWidth() <= 0 || equation->getHeight() <= 0) {
        return {};
    }
    QImage image(equation->getWidth() + 16, equation->getHeight() + 16,
                 QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    {
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        tex::Graphics2D_qt graphics(&painter);
        equation->draw(graphics, 8, 8);
    }
    // A fraction rule alone can survive a font rasterisation failure.
    // Require glyphs on the left and both sides of the fraction on the right.
    bool integral = false;
    bool numerator = false;
    bool denominator = false;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (!qAlpha(image.pixel(x, y))) {
                continue;
            }
            integral |= x < image.width() / 4;
            if (x > image.width() * 3 / 4) {
                numerator |= y < image.height() * 2 / 5;
                denominator |= y > image.height() * 3 / 5;
            }
        }
    }
    return integral && numerator && denominator ? image : QImage{};
}

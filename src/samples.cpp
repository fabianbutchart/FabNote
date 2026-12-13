#include "samples.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QXmlStreamReader>
#include <cmark-gfm.h>
#include <cmark-gfm-core-extensions.h>
#include <latex.h>
#include <platform/qt/graphic_qt.h>
#include <memory>

bool checkGfm() {
    cmark_gfm_core_extensions_ensure_registered();
    auto *table = cmark_find_syntax_extension("table");
    std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(
        cmark_parser_new(CMARK_OPT_DEFAULT), cmark_parser_free);
    if (!parser || !table || !cmark_parser_attach_syntax_extension(parser.get(), table)) {
        return false;
    }
    constexpr char sample[] = "| x | y |\n|---|---|\n| 1 | 2 |\n";
    cmark_parser_feed(parser.get(), sample, sizeof(sample) - 1);
    std::unique_ptr<cmark_node, decltype(&cmark_node_free)> root(
        cmark_parser_finish(parser.get()), cmark_node_free);
    auto *node = root ? cmark_node_first_child(root.get()) : nullptr;
    return node && cmark_node_get_syntax_extension(node) == table
        && cmark_gfm_extensions_get_table_columns(node) == 2;
}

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

#include "samples.hpp"

#include <cmark-gfm.h>
#include <cmark-gfm-core-extensions.h>
#include <memory>

bool checkGfm() {
    cmark_gfm_core_extensions_ensure_registered();
    auto *table = cmark_find_syntax_extension("table");
    const std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(
        cmark_parser_new(CMARK_OPT_DEFAULT), cmark_parser_free);
    if (!parser || !table || !cmark_parser_attach_syntax_extension(parser.get(), table)) {
        return false;
    }
    constexpr char sample[] = "| x | y |\n|---|---|\n| 1 | 2 |\n";
    cmark_parser_feed(parser.get(), sample, sizeof(sample) - 1);
    const std::unique_ptr<cmark_node, decltype(&cmark_node_free)> root(
        cmark_parser_finish(parser.get()), cmark_node_free);
    auto *node = root ? cmark_node_first_child(root.get()) : nullptr;
    return node && cmark_node_get_syntax_extension(node) == table
        && cmark_gfm_extensions_get_table_columns(node) == 2;
}

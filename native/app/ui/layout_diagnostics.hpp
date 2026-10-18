#pragma once

#include <borealis/core/view.hpp>

namespace hongguo::ui {

void logViewRect(const char* tag, brls::View* v);
void logCatalogLayoutTree(brls::View* tab, brls::View* content, brls::View* scroll, brls::View* grid,
                          brls::View* first_poster);
void logFirstFramesRenderDiagnostics(int frame_index);
void noteCoverLoadResult(bool ok);

}  // namespace hongguo::ui

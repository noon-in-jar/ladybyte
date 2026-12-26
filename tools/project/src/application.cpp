#ifndef __EMSCRIPTEN__
#include "application.h"

#include <ladybyte/assets.h>
#include <ladybyte/project.h>

namespace @NAMESPACE@ {
  void initializeStyles(ladybyte::ui::Context& context,
    ladybyte::resources::ResourceManager& manager) {
    ladybyte::assets::bindStyles(context, manager);
    for (auto uri : ladybyte::project::styles) {
      context.attachStyleSheet(uri);
    }
    mountApplication(context);
  }
}
#endif

#pragma once
#include <ladybyte/ui/context.h>

namespace ladybyte::resources {
  class ResourceManager;
}

namespace @NAMESPACE@ {
  void mountApplication(ladybyte::ui::Context& context);
  void initializeStyles(ladybyte::ui::Context&, ladybyte::resources::ResourceManager&);
}

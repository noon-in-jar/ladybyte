#pragma once

#include <ladybyte/css/media.h>

namespace ladybyte::ui::detail {
  // The owned SDL, AppKit and UIKit document pipelines render native widgets
  // and compiled LBX C++ descriptions. Neither initial document loading nor
  // the retained UI lifetime executes document scripts. C++ callbacks,
  // reactive state, navigation and native events remain fully functional.
  // This is a pipeline capability, not a platform preference or a default
  // for an arbitrary embedded Context/StyleTree.
  constexpr css::MediaScripting nativeDocumentScripting() noexcept {
    return css::MediaScripting::None;
  }
}

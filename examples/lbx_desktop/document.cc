#include "document.h"

namespace editor {
  std::vector<Document> initialDocuments() {
    return {{1, "Scene"}, {2, "Camera"}, {3, "Light"}};
  }
}  // namespace editor

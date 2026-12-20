#pragma once
#include <string>
#include <vector>

namespace editor {
  struct Document {
      int id;
      std::string name;
      bool operator==(const Document&) const = default;
  };

  std::vector<Document> initialDocuments();
}  // namespace editor

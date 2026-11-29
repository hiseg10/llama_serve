#pragma once

#include <filesystem>
#include <vector>

#include "catalog/model_entry.hpp"

namespace llama_serve {

// Loads and owns the local models catalog.
class Catalog {
 public:
  // Returns an empty catalog when the file is missing or invalid.
  static Catalog Load(const std::filesystem::path& path);

  const std::vector<ModelEntry>& models() const { return models_; }
  const ModelEntry* FindByName(const std::string& name) const;

 private:
  std::vector<ModelEntry> models_;
};

}  // namespace llama_serve

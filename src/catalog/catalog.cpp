#include "catalog/catalog.hpp"

#include <fstream>

#include <nlohmann/json.hpp>

namespace llama_serve {

Catalog Catalog::Load(const std::filesystem::path& path) {
  Catalog catalog;
  std::ifstream in(path);
  if (!in) return catalog;

  nlohmann::json j;
  try {
    in >> j;
  } catch (const nlohmann::json::exception&) {
    return catalog;
  }

  if (!j.is_object() || !j.contains("models") || !j["models"].is_array()) {
    return catalog;
  }

  for (const auto& item : j["models"]) {
    if (!item.is_object()) continue;
    ModelEntry entry;
    entry.name = item.value("name", "");
    entry.path = item.value("path", "");
    entry.description = item.value("description", "");
    entry.category = item.value("category", "");
    entry.size_mb = item.value("size_mb", 0.0);
    entry.q4k_mb = item.value("q4k_mb", 0.0);
    entry.rating = item.value("rating", 0.0);
    entry.downloads = item.value("downloads", 0);
    if (entry.name.empty() || entry.path.empty()) continue;
    catalog.models_.push_back(std::move(entry));
  }
  return catalog;
}

const ModelEntry* Catalog::FindByName(const std::string& name) const {
  for (const auto& model : models_) {
    if (model.name == name) return &model;
  }
  return nullptr;
}

}  // namespace llama_serve

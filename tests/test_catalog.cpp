#include <doctest/doctest.h>

#include <filesystem>

#include "catalog/catalog.hpp"

#ifndef LLAMA_SERVE_SOURCE_DIR
#define LLAMA_SERVE_SOURCE_DIR "."
#endif

using llama_serve::Catalog;

TEST_CASE("load models catalog") {
  const auto path = std::filesystem::path(LLAMA_SERVE_SOURCE_DIR) / "data" /
                    "models_catalog.json";
  const Catalog cat = Catalog::Load(path);

  REQUIRE(!cat.models().empty());
  REQUIRE(cat.models().size() == 4);

  const auto* first = &cat.models().front();
  REQUIRE(!first->name.empty());
  REQUIRE(!first->path.empty());
  REQUIRE(first->q4k_mb > 0.0);
  REQUIRE(first->rating > 0.0);
}

TEST_CASE("catalog find by name") {
  const auto path = std::filesystem::path(LLAMA_SERVE_SOURCE_DIR) / "data" /
                    "models_catalog.json";
  const Catalog cat = Catalog::Load(path);

  const auto* model = cat.FindByName(cat.models().front().name);
  REQUIRE(model != nullptr);
  REQUIRE(model->path == cat.models().front().path);
  REQUIRE(cat.FindByName("no-such-model") == nullptr);
}

TEST_CASE("catalog missing file is empty") {
  const Catalog cat = Catalog::Load(
      std::filesystem::temp_directory_path() / "llama_serve_missing.json");
  REQUIRE(cat.models().empty());
}

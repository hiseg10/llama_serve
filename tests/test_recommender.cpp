#include <doctest/doctest.h>

#include "catalog/recommender.hpp"

using llama_serve::HardwareProfile;
using llama_serve::ModelEntry;
using llama_serve::Recommender;

namespace {

HardwareProfile MakeHw(std::uint64_t available_gb) {
  HardwareProfile hw;
  hw.total_ram_bytes = available_gb << 30;
  hw.available_ram_bytes = available_gb << 30;
  hw.cpu_logical_threads = 12;
  return hw;
}

}  // namespace

TEST_CASE("recommend fits ram") {
  const HardwareProfile hw = MakeHw(12);  // 12 GiB available

  std::vector<ModelEntry> models = {
      {"small", "a/b:Q4_K_M", "", "", 6000.0, 5000.0, 9.0, 0},
      {"huge", "c/d:Q4_K_M", "", "", 60000.0, 55000.0, 9.5, 0},
  };

  const Recommender rec;
  const auto out = rec.Recommend(models, hw);

  REQUIRE(out.size() == 2);

  // Best score first: the fitting model must rank above the oversized one.
  REQUIRE(out[0].model.name == "small");
  REQUIRE(out[0].fits == true);
  REQUIRE(out[0].score > 0.0);

  const auto& huge = out[1];
  REQUIRE(huge.model.name == "huge");
  REQUIRE(huge.fits == false);
  REQUIRE(huge.score == 0.0);
  REQUIRE(huge.reason.find("RAM") != std::string::npos);
}

TEST_CASE("recommend orders fitting models by score") {
  const HardwareProfile hw = MakeHw(32);

  std::vector<ModelEntry> models = {
      {"rated", "a/b:Q4_K_M", "", "", 8000.0, 7000.0, 9.5, 0},
      {"plain", "c/d:Q4_K_M", "", "", 4000.0, 3000.0, 7.0, 0},
  };

  const Recommender rec(0.10);
  const auto out = rec.Recommend(models, hw);

  REQUIRE(out.size() == 2);
  REQUIRE(out[0].model.name == "rated");
  REQUIRE(out[1].model.name == "plain");
  REQUIRE(out[0].fits);
  REQUIRE(out[1].fits);
}

TEST_CASE("recommender clamps headroom") {
  const HardwareProfile hw = MakeHw(1);
  std::vector<ModelEntry> models = {
      {"tiny", "a/b:Q4_K_M", "", "", 100.0, 80.0, 5.0, 0},
  };

  const Recommender wild(5.0);  // absurd headroom must be clamped to 0.9
  const auto out = wild.Recommend(models, hw);
  REQUIRE(out.size() == 1);
  REQUIRE(out[0].fits == true);
}

TEST_CASE("recommend checks disk when known") {
  HardwareProfile hw = MakeHw(32);
  hw.disk_path = "E:\\";
  hw.disk_free_bytes = 1000ull << 20;  // only 1000 MB free

  std::vector<ModelEntry> models = {
      {"big", "a/b:Q4_K_M", "", "", 8000.0, 7000.0, 9.0, 0},
  };

  const Recommender rec;
  const auto out = rec.Recommend(models, hw);
  REQUIRE(out.size() == 1);
  REQUIRE(out[0].fits == false);
  REQUIRE(out[0].score == 0.0);
  REQUIRE(out[0].reason.find("disco") != std::string::npos);
}

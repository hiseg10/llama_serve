#include <doctest/doctest.h>

#include <filesystem>

#include "app/config.hpp"

using llama_serve::Config;

TEST_CASE("config json roundtrip") {
  Config c;
  c.port = 1234;
  c.default_repo = "unsloth/Qwen3.5-2B-GGUF:Q8_0";
  c.local_model = "models/model.Q8_0.gguf";
  c.context_size = 8192;
  c.jinja = false;
  c.gpu_layers = 20;

  const auto j = c.ToJson();
  const Config c2 = Config::FromJson(j);

  REQUIRE(c2.host == "127.0.0.1");
  REQUIRE(c2.port == 1234);
  REQUIRE(c2.default_repo == "unsloth/Qwen3.5-2B-GGUF:Q8_0");
  REQUIRE(c2.local_model == "models/model.Q8_0.gguf");
  REQUIRE(c2.context_size == 8192);
  REQUIRE(c2.jinja == false);
  REQUIRE(c2.gpu_layers == 20);
}

TEST_CASE("config save load file") {
  const auto path = std::filesystem::temp_directory_path() /
                    "llama_serve_test_config.json";
  std::filesystem::remove(path);

  Config c;
  c.port = 9009;
  c.llama_exe = "vendor/llama.exe";
  c.local_model = "models/local.gguf";
  c.Save(path);

  const Config loaded = Config::Load(path);
  REQUIRE(loaded.port == 9009);
  REQUIRE(loaded.llama_exe == "vendor/llama.exe");
  REQUIRE(loaded.local_model == "models/local.gguf");

  std::filesystem::remove(path);
}

TEST_CASE("config missing file returns defaults") {
  const Config c =
      Config::Load(std::filesystem::temp_directory_path() /
                   "llama_serve_no_such_config.json");
  REQUIRE(c.port == 8009);
  REQUIRE(c.host == "127.0.0.1");
  REQUIRE(c.models_dir == "models");
}

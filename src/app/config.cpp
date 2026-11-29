#include "app/config.hpp"

#include <fstream>
#include <stdexcept>

namespace llama_serve {

Config Config::FromJson(const nlohmann::json& j) {
  Config c;
  c.host = j.value("host", c.host);
  c.port = j.value("port", c.port);
  c.llama_exe = j.value("llama_exe", c.llama_exe);
  c.default_repo = j.value("default_repo", c.default_repo);
  c.local_model = j.value("local_model", c.local_model);
  c.models_dir = j.value("models_dir", c.models_dir);
  c.context_size = j.value("context_size", c.context_size);
  c.jinja = j.value("jinja", c.jinja);
  c.gpu_layers = j.value("gpu_layers", c.gpu_layers);
  return c;
}

nlohmann::json Config::ToJson() const {
  return nlohmann::json{
      {"host", host},
      {"port", port},
      {"llama_exe", llama_exe},
      {"default_repo", default_repo},
      {"local_model", local_model},
      {"models_dir", models_dir},
      {"context_size", context_size},
      {"jinja", jinja},
      {"gpu_layers", gpu_layers},
  };
}

Config Config::Load(const std::filesystem::path& path) {
  std::ifstream in(path);
  if (!in) return Config{};
  nlohmann::json j;
  try {
    in >> j;
  } catch (const nlohmann::json::exception&) {
    return Config{};
  }
  return FromJson(j);
}

void Config::Save(const std::filesystem::path& path) const {
  std::ofstream out(path);
  if (!out) {
    throw std::runtime_error("cannot write config: " + path.string());
  }
  out << ToJson().dump(2) << '\n';
}

}  // namespace llama_serve

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "catalog/recommender.hpp"
#include "hardware/hardware.hpp"
#include "hf/api.hpp"

namespace llama_serve::tray::dialogs::format {

std::string PathToUtf8(const std::filesystem::path& path);
std::string Bytes(std::uint64_t bytes);
std::string OneDecimal(double value);
std::string Recommendation(const Recommendation& rec);
std::string RemoteModel(const hf::RemoteModel& model);

struct LocalModel {
  std::filesystem::path path;
  std::string name;
  std::uint64_t size = 0;
};
std::vector<LocalModel> ListLocalModels(const std::filesystem::path& dir);
std::string LocalModelLine(const LocalModel& model);

std::string Hardware(const HardwareProfile& hw);
std::string Progress(std::uint64_t done, std::uint64_t total);

// Helpers for converting a catalog "repo:QUANT" into HF URLs/files.
std::string RepoId(std::string_view path);
std::string Quant(std::string_view path);
std::string FileName(std::string_view path);
std::string PickGgufFile(const std::vector<std::string>& files,
                         std::string_view quant);

}  // namespace llama_serve::tray::dialogs::format

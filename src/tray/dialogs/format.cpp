#include "tray/dialogs/format.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>

namespace llama_serve::tray::dialogs::format {
namespace {

constexpr double kKiB = 1024.0;
constexpr double kMiB = kKiB * 1024.0;
constexpr double kGiB = kMiB * 1024.0;

std::string Format(const char* pattern, double value) {
  char buffer[64]{};
  std::snprintf(buffer, sizeof(buffer), pattern, value);
  std::string text(buffer);
  std::replace(text.begin(), text.end(), '.', ',');
  return text;
}

std::string Lower(std::string_view value) {
  std::string out(value);
  std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return out;
}

std::string ToUtf8(const std::filesystem::path& path) {
  const auto u8 = path.u8string();
  return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

bool HasGgufExtension(const std::filesystem::path& path) {
  return Lower(ToUtf8(path.extension())) == ".gguf";
}

}  // namespace

std::string PathToUtf8(const std::filesystem::path& path) {
  return ToUtf8(path);
}

std::string Bytes(std::uint64_t bytes) {
  const double value = static_cast<double>(bytes);
  if (value < kKiB) return std::to_string(bytes) + " B";
  if (value < kMiB) return Format("%.1f KiB", value / kKiB);
  if (value < kGiB) return Format("%.1f MiB", value / kMiB);
  return Format("%.2f GiB", value / kGiB);
}

std::string OneDecimal(double value) { return Format("%.1f", value); }

std::string Recommendation(const ::llama_serve::Recommendation& rec) {
  std::string out = rec.fits ? "[ok] " : "[--] ";
  out += rec.model.name + " | nota " + OneDecimal(rec.model.rating);
  out += " | " + rec.reason;
  return out;
}

std::string RemoteModel(const hf::RemoteModel& model) {
  std::string out = model.id + " | downloads " + std::to_string(model.downloads);
  out += " | likes " + std::to_string(model.likes);
  if (!model.last_modified.empty()) {
    out += " | atualizado " + model.last_modified;
  }
  return out;
}

std::vector<LocalModel> ListLocalModels(const std::filesystem::path& dir) {
  std::vector<LocalModel> out;
  std::error_code ec;
  if (!std::filesystem::is_directory(dir, ec) || ec) return out;

  std::filesystem::recursive_directory_iterator it(
      dir, std::filesystem::directory_options::skip_permission_denied, ec);
  std::filesystem::recursive_directory_iterator end;
  for (; !ec && it != end; it.increment(ec)) {
    std::error_code entry_ec;
    if (!it->is_regular_file(entry_ec) || entry_ec) continue;
    if (!HasGgufExtension(it->path())) continue;
    const auto size = it->file_size(entry_ec);
    if (entry_ec) continue;
    out.push_back({it->path(), ToUtf8(it->path().filename()), size});
  }
  std::sort(out.begin(), out.end(), [](const LocalModel& a,
                                       const LocalModel& b) {
    if (a.name != b.name) return a.name < b.name;
    return a.path < b.path;
  });
  return out;
}

std::string LocalModelLine(const LocalModel& model) {
  return model.name + " | " + Bytes(model.size);
}

std::string Hardware(const HardwareProfile& hw) {
  std::string out = "CPU: ";
  out += hw.cpu_name.empty() ? "(desconhecida)" : hw.cpu_name;
  out += "\nNucleos: " + std::to_string(hw.cpu_physical_cores) +
         " fisicos / " + std::to_string(hw.cpu_logical_threads) + " threads";
  out += "\nAVX: avx2=" + std::string(hw.avx2 ? "sim" : "nao") +
         ", avx512=" + std::string(hw.avx512 ? "sim" : "nao");
  out += "\nRAM: " + OneDecimal(hw.total_ram_bytes / kGiB) + " GiB total, " +
         OneDecimal(hw.available_ram_bytes / kGiB) + " GiB disponivel";

  out += "\nGPU: ";
  if (hw.gpus.empty()) {
    out += "(nenhuma detectada)";
  } else {
    for (size_t i = 0; i < hw.gpus.size(); ++i) {
      if (i != 0) out += "\n     ";
      out += hw.gpus[i].name;
      if (hw.gpus[i].dedicated_bytes > 0) {
        out += " (" + OneDecimal(hw.gpus[i].dedicated_bytes / kGiB) +
               " GiB dedicada)";
      }
      if (!hw.gpus[i].adapter) out += " [software]";
    }
  }

  out += "\nDisco: ";
  if (hw.disk_path.empty()) {
    out += "(desconhecido)";
  } else {
    out += hw.disk_path + " - " + OneDecimal(hw.disk_free_bytes / kGiB) +
           " GiB livres de " + OneDecimal(hw.disk_total_bytes / kGiB) +
           " GiB";
  }
  return out;
}

std::string Progress(std::uint64_t done, std::uint64_t total) {
  std::string out = "baixados " + Bytes(done);
  if (total == 0) {
    out += " (tamanho desconhecido)";
    return out;
  }
  const int percent = static_cast<int>(
      std::clamp((static_cast<double>(done) / static_cast<double>(total)) * 100.0,
                 0.0, 100.0));
  out += " de " + Bytes(total) + " (" + std::to_string(percent) + "%)";
  return out;
}

std::string RepoId(std::string_view path) {
  const size_t colon = path.rfind(':');
  return std::string(colon == std::string_view::npos ? path
                                                     : path.substr(0, colon));
}

std::string Quant(std::string_view path) {
  const size_t colon = path.rfind(':');
  if (colon == std::string_view::npos) return {};
  return std::string(path.substr(colon + 1));
}

std::string FileName(std::string_view path) {
  const size_t slash = path.find_last_of("/\\");
  return std::string(slash == std::string_view::npos ? path
                                                     : path.substr(slash + 1));
}

std::string PickGgufFile(const std::vector<std::string>& files,
                         std::string_view quant) {
  if (files.empty()) return {};
  if (!quant.empty()) {
    const std::string wanted = Lower(quant);
    for (const auto& file : files) {
      if (Lower(file).find(wanted) != std::string::npos) return file;
    }
    return {};
  }
  for (const auto& file : files) {
    if (Lower(file).find("q4_k_m") != std::string::npos) return file;
  }
  return files.front();
}

}  // namespace llama_serve::tray::dialogs::format

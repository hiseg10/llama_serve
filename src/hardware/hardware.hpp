#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace llama_serve {

struct GpuInfo {
  std::string name;
  std::uint64_t dedicated_bytes = 0;
  std::uint64_t shared_bytes = 0;
  bool adapter = false;  // true = hardware adapter (not software)
};

struct HardwareProfile {
  std::string cpu_name;                 // "Intel(R) Core(TM) i5-13420H ..."
  std::uint64_t total_ram_bytes = 0;
  std::uint64_t available_ram_bytes = 0;
  int cpu_physical_cores = 0;           // cores (hybrid P+E counted)
  int cpu_logical_threads = 0;
  bool avx2 = false;
  bool avx512 = false;
  std::vector<GpuInfo> gpus;
  std::uint64_t disk_total_bytes = 0;   // volume of the portable root
  std::uint64_t disk_free_bytes = 0;
  std::string disk_path;                // e.g. "E:\\"
};

// Detects CPU (name/cores/flags), RAM, GPUs (DXGI) and disk of exe_dir.
// disk_* refer to the volume holding exe_dir (portable root).
HardwareProfile DetectHardware(const std::filesystem::path& exe_dir = {});

// One-line human readable summary (UTF-8).
std::string Describe(const HardwareProfile& hw);

}  // namespace llama_serve

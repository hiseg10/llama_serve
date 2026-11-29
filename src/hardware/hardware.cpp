#include "hardware/hardware.hpp"

#include <windows.h>

#include <dxgi.h>
#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "util/fs.hpp"
#include "util/str.hpp"

namespace llama_serve {
namespace {

bool CpuFlag(int leaf, int subleaf, int bit) {
  int regs[4]{};
  __cpuidex(regs, leaf, subleaf);
  return (regs[2] & (1 << bit)) != 0;
}

// Brand string via __cpuid 0x80000002-0x80000004 (48 chars max).
std::string CpuBrand() {
  int regs[4]{};
  __cpuid(regs, static_cast<int>(0x80000000u));
  if (static_cast<unsigned>(regs[0]) < 0x80000004u) return {};

  char name[49]{};
  for (unsigned leaf = 0x80000002u; leaf <= 0x80000004u; ++leaf) {
    __cpuid(regs, static_cast<int>(leaf));
    std::memcpy(name + (leaf - 0x80000002u) * 16, regs, 16);
  }

  std::string brand(name);
  // cpuid pads with spaces; trim both ends.
  const auto begin = brand.find_first_not_of(' ');
  if (begin == std::string::npos) return {};
  const auto end = brand.find_last_not_of(' ');
  return brand.substr(begin, end - begin + 1);
}

// Physical cores via GetLogicalProcessorInformationEx (handles hybrid P+E).
int PhysicalCores() {
  DWORD len = 0;
  GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &len);
  if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || len == 0) {
    SYSTEM_INFO sys{};
    GetSystemInfo(&sys);
    return static_cast<int>(sys.dwNumberOfProcessors);
  }

  std::vector<unsigned char> buffer(len);
  auto* info = reinterpret_cast<SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(
      buffer.data());
  if (!GetLogicalProcessorInformationEx(RelationProcessorCore, info, &len)) {
    SYSTEM_INFO sys{};
    GetSystemInfo(&sys);
    return static_cast<int>(sys.dwNumberOfProcessors);
  }

  int cores = 0;
  const auto* base = buffer.data();
  std::size_t offset = 0;
  // Entries are variable-sized (Relationship + Size + payload); never walk
  // with sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX) — it is larger than
  // a single RelationProcessorCore entry and would drop the last one.
  constexpr std::size_t kHeader = sizeof(LOGICAL_PROCESSOR_RELATIONSHIP) +
                                  sizeof(DWORD);
  while (offset + kHeader <= len) {
    const auto* entry = reinterpret_cast<
        const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(base + offset);
    if (entry->Size < kHeader || offset + entry->Size > len) break;
    if (entry->Relationship == RelationProcessorCore) ++cores;
    offset += entry->Size;
  }
  return cores > 0 ? cores : 0;
}

void DetectDisk(HardwareProfile& hw, const std::filesystem::path& exe_dir) {
  const std::filesystem::path dir =
      exe_dir.empty() ? fs::ExeDir() : exe_dir;

  ULARGE_INTEGER free_bytes{};
  ULARGE_INTEGER total_bytes{};
  if (GetDiskFreeSpaceExW(dir.c_str(), &free_bytes, &total_bytes, nullptr)) {
    hw.disk_free_bytes = free_bytes.QuadPart;
    hw.disk_total_bytes = total_bytes.QuadPart;
    hw.disk_path = str::WideToUtf8(
        std::filesystem::path(dir.root_path()).wstring());
  }
}

void DetectGpus(HardwareProfile& hw) {
  IDXGIFactory1* factory = nullptr;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return;

  for (UINT i = 0;; ++i) {
    IDXGIAdapter1* adapter = nullptr;
    if (factory->EnumAdapters1(i, &adapter) == DXGI_ERROR_NOT_FOUND) break;
    DXGI_ADAPTER_DESC1 desc{};
    adapter->GetDesc1(&desc);
    if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
      GpuInfo gpu;
      gpu.name = str::WideToUtf8(desc.Description);
      gpu.dedicated_bytes = desc.DedicatedVideoMemory;
      gpu.shared_bytes = desc.SharedSystemMemory;
      gpu.adapter = true;
      hw.gpus.push_back(std::move(gpu));
    }
    adapter->Release();
  }
  factory->Release();
}

}  // namespace

HardwareProfile DetectHardware(const std::filesystem::path& exe_dir) {
  HardwareProfile hw;

  MEMORYSTATUSEX mem{};
  mem.dwLength = sizeof(mem);
  if (GlobalMemoryStatusEx(&mem)) {
    hw.total_ram_bytes = mem.ullTotalPhys;
    hw.available_ram_bytes = mem.ullAvailPhys;
  }

  SYSTEM_INFO sys{};
  GetSystemInfo(&sys);
  hw.cpu_logical_threads = static_cast<int>(sys.dwNumberOfProcessors);
  hw.cpu_physical_cores = PhysicalCores();
  if (hw.cpu_physical_cores <= 0) {
    hw.cpu_physical_cores = hw.cpu_logical_threads;
  }

  hw.cpu_name = CpuBrand();
  hw.avx2 = CpuFlag(7, 0, 5);
  hw.avx512 = CpuFlag(7, 0, 16);

  DetectGpus(hw);
  DetectDisk(hw, exe_dir);
  return hw;
}

std::string Describe(const HardwareProfile& hw) {
  auto gib = [](std::uint64_t bytes) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.1f",
                  static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    return std::string(buf);
  };

  std::string out;
  if (!hw.cpu_name.empty()) out += hw.cpu_name + ", ";
  out += "RAM " + gib(hw.total_ram_bytes) + " GiB";
  out += ", " + std::to_string(hw.cpu_physical_cores) + " cores/" +
         std::to_string(hw.cpu_logical_threads) + " threads";
  if (hw.avx2) out += ", AVX2";
  if (hw.avx512) out += ", AVX512";
  if (!hw.disk_path.empty()) {
    out += ", disco " + hw.disk_path + " " + gib(hw.disk_free_bytes) + " livres";
  }
  for (const auto& gpu : hw.gpus) {
    out += ", GPU " + gpu.name + " (" + gib(gpu.dedicated_bytes) + " GiB)";
  }
  return out;
}

}  // namespace llama_serve

#include <doctest/doctest.h>

#include "hardware/hardware.hpp"
#include "util/fs.hpp"

using llama_serve::Describe;
using llama_serve::DetectHardware;

TEST_CASE("detect hardware basics") {
  const auto hw = DetectHardware(llama_serve::fs::ExeDir());

  REQUIRE(hw.total_ram_bytes > 0);
  REQUIRE(hw.available_ram_bytes > 0);
  REQUIRE(hw.available_ram_bytes <= hw.total_ram_bytes);

  REQUIRE(hw.cpu_logical_threads >= 1);
  REQUIRE(hw.cpu_physical_cores >= 1);
  REQUIRE(hw.cpu_physical_cores <= hw.cpu_logical_threads);

  REQUIRE(!hw.cpu_name.empty());
  REQUIRE(hw.cpu_name.front() != ' ');
  REQUIRE(hw.cpu_name.back() != ' ');
}

TEST_CASE("detect hardware disk") {
  const auto hw = DetectHardware(llama_serve::fs::ExeDir());

  REQUIRE(!hw.disk_path.empty());
  REQUIRE(hw.disk_total_bytes > 0);
  REQUIRE(hw.disk_free_bytes > 0);
  REQUIRE(hw.disk_free_bytes <= hw.disk_total_bytes);
}

TEST_CASE("describe hardware summary") {
  llama_serve::HardwareProfile hw;
  hw.cpu_name = "Test CPU";
  hw.total_ram_bytes = 8ull << 30;
  hw.cpu_physical_cores = 4;
  hw.cpu_logical_threads = 8;
  hw.avx2 = true;
  hw.disk_path = "E:\\";
  hw.disk_free_bytes = 100ull << 30;

  const std::string s = Describe(hw);
  REQUIRE(s.find("Test CPU") != std::string::npos);
  REQUIRE(s.find("RAM 8.0 GiB") != std::string::npos);
  REQUIRE(s.find("4 cores/8 threads") != std::string::npos);
  REQUIRE(s.find("AVX2") != std::string::npos);
  REQUIRE(s.find("E:\\") != std::string::npos);
}

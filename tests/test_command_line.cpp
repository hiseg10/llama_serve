#include <doctest/doctest.h>

#include "server/command_line.hpp"

using llama_serve::BuildArgs;
using llama_serve::BuildCommandLine;
using llama_serve::ServeArgs;

TEST_CASE("build llama serve args") {
  ServeArgs a;
  a.repo = "unsloth/Qwen3.5-2B-GGUF:Q8_0";
  a.port = 8009;
  a.context = 4096;
  a.jinja = true;

  const std::string s = BuildArgs(a);
  REQUIRE(s.rfind("serve", 0) == 0);
  REQUIRE(s.find("-hf unsloth/Qwen3.5-2B-GGUF:Q8_0") != std::string::npos);
  REQUIRE(s.find("--host 127.0.0.1") != std::string::npos);
  REQUIRE(s.find("--port 8009") != std::string::npos);
  REQUIRE(s.find("--ctx-size 4096") != std::string::npos);
  REQUIRE(s.find("--jinja") != std::string::npos);
  REQUIRE(s.find("-ngl") == std::string::npos);
}

TEST_CASE("local model file uses -m") {
  ServeArgs a;
  a.repo.clear();
  a.model_file = "models/qwen.gguf";
  a.jinja = false;
  a.gpu_layers = 12;

  const std::string s = BuildArgs(a);
  REQUIRE(s.find("-m models/qwen.gguf") != std::string::npos);
  REQUIRE(s.find("-hf") == std::string::npos);
  REQUIRE(s.find("--jinja") == std::string::npos);
  REQUIRE(s.find("-ngl 12") != std::string::npos);
}

TEST_CASE("local model path with spaces is quoted") {
  ServeArgs a;
  a.repo.clear();
  a.model_file = "E:\\Meus Modelos\\qwen gguf.gguf";

  const std::string s = BuildArgs(a);
  REQUIRE(s.find("-m \"E:\\Meus Modelos\\qwen gguf.gguf\"") != std::string::npos);
}

TEST_CASE("build command line quotes exe") {
  ServeArgs a;
  a.repo = "org/model-GGUF:Q4_K_M";
  const std::wstring cmd = BuildCommandLine(a, L"C:\\llama\\llama.exe");
  REQUIRE(cmd.find(L"\"C:\\llama\\llama.exe\"") == 0);
  REQUIRE(cmd.find(L"--port 8009") != std::wstring::npos);
}

#include <doctest/doctest.h>

#include <windows.h>

#include <string>

#include "server/process.hpp"

using llama_serve::ServerProcess;

namespace {

std::wstring ComSpec() {
  wchar_t buffer[MAX_PATH]{};
  const DWORD len = GetEnvironmentVariableW(L"COMSPEC", buffer, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) return L"C:\\Windows\\System32\\cmd.exe";
  return buffer;
}

std::wstring QuotedComSpec() {
  return L'"' + ComSpec() + L'"';
}

}  // namespace

TEST_CASE("server process reports exit code") {
  ServerProcess process;
  REQUIRE(process.Start(QuotedComSpec() + L" /c exit 7", L""));

  for (int i = 0; i < 200 && process.Running(); ++i) Sleep(50);
  REQUIRE_FALSE(process.Running());
  REQUIRE(process.ExitCode() == 7);
}

TEST_CASE("server process stop kills the job") {
  ServerProcess process;
  // Loopback-only child that lives for ~30 s unless the job kills it.
  REQUIRE(process.Start(
      QuotedComSpec() + L" /c ping -n 30 127.0.0.1 >nul", L""));
  Sleep(300);
  REQUIRE(process.Running());

  process.Stop();
  REQUIRE_FALSE(process.Running());
}

TEST_CASE("server process fails on missing executable") {
  ServerProcess process;
  REQUIRE_FALSE(process.Start(L"C:\\llama_serve_missing\\nope.exe", L""));
  REQUIRE_FALSE(process.Running());
}

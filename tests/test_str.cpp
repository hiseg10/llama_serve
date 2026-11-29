#include <doctest/doctest.h>

#include "util/str.hpp"

using llama_serve::str::Utf8ToWide;
using llama_serve::str::WideToUtf8;

TEST_CASE("utf8 utf16 roundtrip") {
  const std::string utf8 = "caf\xC3\xA9 \xE2\x9C\x93 100%";

  const std::wstring wide = Utf8ToWide(utf8);
  REQUIRE(!wide.empty());
  REQUIRE(WideToUtf8(wide) == utf8);
}

TEST_CASE("utf8 empty string") {
  REQUIRE(Utf8ToWide("").empty());
  REQUIRE(WideToUtf8(L"").empty());
}

TEST_CASE("utf8 non ascii roundtrip") {
  const std::string utf8 = "Qwen3.5-2B \xE6\xA8\xA1\xE5\x9E\x8B";
  REQUIRE(WideToUtf8(Utf8ToWide(utf8)) == utf8);
}

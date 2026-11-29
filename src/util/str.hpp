#pragma once

#include <string>
#include <string_view>

namespace llama_serve::str {

std::wstring Utf8ToWide(std::string_view utf8);
std::string WideToUtf8(std::wstring_view wide);

}  // namespace llama_serve::str

#include <windows.h>

#include <string>
#include <vector>

#include "app/app.hpp"
#include "util/str.hpp"

int wmain(int argc, wchar_t** argv) {
  // Internal strings are UTF-8; make the Windows console decode them as such.
  SetConsoleCP(CP_UTF8);
  SetConsoleOutputCP(CP_UTF8);

  std::vector<std::string> args;
  args.reserve(argc > 0 ? static_cast<size_t>(argc - 1) : 0);
  for (int i = 1; i < argc; ++i) {
    args.push_back(llama_serve::str::WideToUtf8(argv[i]));
  }
  llama_serve::App app;
  return app.Run(args);
}

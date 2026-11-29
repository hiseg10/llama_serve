#pragma once

#include <windows.h>

#include <filesystem>
#include <functional>
#include <string>

namespace llama_serve::tray::dialogs {

struct HardwareDialogOptions {
  std::filesystem::path exe_dir;  // empty = fs::ExeDir()
};

struct ModelsDialogOptions {
  using OnSelectedFn = std::function<void(const std::string& repo)>;

  std::filesystem::path exe_dir;  // empty = fs::ExeDir()
  std::string initial_query;      // UTF-8, pre-fills the search box
  bool search_on_open = false;    // starts a HF search for initial_query
  OnSelectedFn on_model_selected;
};

// text is UTF-8.
void ShowMainPanel(HWND parent, const char* text);
void ShowModelsDialog(HWND parent,
                      const ModelsDialogOptions& options = {});
void ShowHardwareDialog(HWND parent,
                        const HardwareDialogOptions& options = {});
void ShowDownloadDialog(HWND parent, const char* model_name);

}  // namespace llama_serve::tray::dialogs

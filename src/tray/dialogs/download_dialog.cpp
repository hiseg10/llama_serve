#include "tray/dialogs/dialogs.hpp"

namespace llama_serve::tray::dialogs {

void ShowDownloadDialog(HWND parent, const char* model_name) {
  ModelsDialogOptions options;
  options.initial_query = model_name != nullptr ? model_name : "";
  options.search_on_open = !options.initial_query.empty();
  ShowModelsDialog(parent, options);
}

}  // namespace llama_serve::tray::dialogs

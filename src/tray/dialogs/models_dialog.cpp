#include "tray/dialogs/dialogs.hpp"

#include <commctrl.h>

#include <algorithm>
#include <atomic>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include "app/config.hpp"
#include "catalog/catalog.hpp"
#include "catalog/recommender.hpp"
#include "hardware/hardware.hpp"
#include "hf/api.hpp"
#include "hf/downloader.hpp"
#include "tray/dialogs/dialog_util.hpp"
#include "tray/dialogs/format.hpp"
#include "util/fs.hpp"
#include "util/log.hpp"
#include "util/str.hpp"

namespace llama_serve::tray::dialogs {
namespace {

constexpr UINT kWorkMessage = WM_APP + 3;
constexpr WPARAM kSearchDone = 1;
constexpr WPARAM kTreeDone = 2;
constexpr WPARAM kProgress = 3;
constexpr WPARAM kDownloadDone = 4;

constexpr int kRecommendLabel = 100;
constexpr int kRecommendList = 101;
constexpr int kResultsList = 102;
constexpr int kSearchEdit = 103;
constexpr int kSearchButton = 104;
constexpr int kStatus = 105;
constexpr int kProgressBar = 106;
constexpr int kHardwareButton = 107;
constexpr int kDownloadButton = 108;
constexpr int kSelectButton = 109;
constexpr int kLocalList = 110;

enum class Operation { None, Search, Tree, Download };

struct Item {
  enum class Kind { Recommendation, Local, Remote } kind = Kind::Recommendation;
  std::string label;
  std::string repo;
  std::string quant;
};

struct SearchPayload {
  std::vector<hf::RemoteModel> models;
  std::string error;
};

struct TreePayload {
  std::string repo;
  std::string quant;
  std::vector<std::string> files;
  std::string error;
};

struct ProgressPayload {
  std::uint64_t done = 0;
  std::uint64_t total = 0;
};

struct DownloadPayload {
  bool ok = false;
  std::string error;
  std::string file;
};

class ModelsState final : public detail::DialogBase {
 public:
  explicit ModelsState(const ModelsDialogOptions& options)
      : exe_dir_(options.exe_dir.empty() ? fs::ExeDir() : options.exe_dir),
        config_(Config::Load(exe_dir_ / "config.json")),
        hardware_(DetectHardware(exe_dir_)),
        initial_query_(options.initial_query),
        search_on_open_(options.search_on_open),
        on_selected_(options.on_model_selected) {
    const auto catalog = Catalog::Load(exe_dir_ / "data" / "models_catalog.json");
    recommendations_ = Recommender().Recommend(catalog.models(), hardware_);
  }

  LRESULT Handle(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) override {
    switch (msg) {
      case WM_CREATE:
        return OnCreate(hwnd);
      case WM_COMMAND:
        return OnCommand(reinterpret_cast<HWND>(lparam),
                         LOWORD(wparam), HIWORD(wparam));
      case kWorkMessage:
        OnWork(wparam, lparam);
        return 0;
      case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
      case WM_DESTROY:
        hwnd_ = nullptr;
        cancel_ = true;
        if (worker_.joinable()) worker_.join();
        operation_ = Operation::None;
        {
          std::lock_guard<std::mutex> lock(in_flight_mutex_);
          in_flight_.clear();
        }
        return 0;
      default:
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
  }

 private:
  LRESULT OnCreate(HWND hwnd) {
    hwnd_ = hwnd;
    detail::AddControl(hwnd, L"STATIC", L"Recomendados para este hardware:", 0,
                       0, 10, 8, 300, 18);
    list_ = detail::AddControl(
        hwnd, L"LISTBOX", nullptr,
        LBS_NOTIFY | LBS_HASSTRINGS | WS_BORDER | WS_VSCROLL, kRecommendList,
        10, 28, 720, 110);
    detail::AddControl(hwnd, L"STATIC", L"Modelos locais em models/:", 0, 0,
                       10, 144, 300, 18);
    local_list_ = detail::AddControl(
        hwnd, L"LISTBOX", nullptr,
        LBS_NOTIFY | LBS_HASSTRINGS | WS_BORDER | WS_VSCROLL, kLocalList, 10,
        162, 720, 70);
    detail::AddControl(hwnd, L"STATIC", L"Buscar modelos GGUF:", 0, 0, 10, 240,
                       300, 18);
    search_edit_ = detail::AddControl(hwnd, L"EDIT", nullptr,
                                      ES_AUTOHSCROLL | WS_BORDER, kSearchEdit,
                                      10, 260, 500, 22);
    search_button_ = detail::AddControl(hwnd, L"BUTTON", L"Buscar", 0,
                                        kSearchButton, 520, 259, 90, 24);
    detail::AddControl(hwnd, L"STATIC", L"Resultados da busca:", 0, 0, 10, 290,
                       300, 18);
    results_ = detail::AddControl(hwnd, L"LISTBOX", nullptr,
                                  LBS_NOTIFY | LBS_HASSTRINGS | WS_BORDER |
                                      WS_VSCROLL,
                                  kResultsList, 10, 308, 720, 88);
    status_ = detail::AddControl(hwnd, L"STATIC", nullptr, SS_PATHELLIPSIS,
                                 kStatus, 10, 402, 720, 18);
    progress_ = detail::AddControl(hwnd, L"msctls_progress32", nullptr, 0,
                                   kProgress, 10, 426, 450, 16);
    SendMessageW(progress_, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    detail::AddControl(hwnd, L"BUTTON", L"Hardware", 0, kHardwareButton, 470,
                       422, 90, 24);
    download_button_ = detail::AddControl(hwnd, L"BUTTON", L"Baixar", 0,
                                          kDownloadButton, 568, 422, 70, 24);
    select_button_ = detail::AddControl(hwnd, L"BUTTON", L"Selecionar", 0,
                                        kSelectButton, 646, 422, 84, 24);

    if (!initial_query_.empty()) {
      detail::SetTextUtf8(search_edit_, initial_query_);
    }
    PopulateRecommendations();
    PopulateLocalModels();
    SetStatus(std::to_string(recommendations_.size()) +
              " recomendacoes (" +
              std::to_string(std::count_if(recommendations_.begin(),
                                           recommendations_.end(),
                                           [](const Recommendation& rec) {
                                             return rec.fits;
                                           })) +
              " cabem na RAM); " + std::to_string(local_items_.size()) +
              " locais");
    if (search_on_open_ && !initial_query_.empty()) StartSearch();
    return 0;
  }

  LRESULT OnCommand(HWND control, WORD id, WORD notification) {
    switch (id) {
      case kRecommendList:
      case kLocalList:
      case kResultsList:
        if (notification == LBN_SELCHANGE) {
          active_list_ = control;
          ClearOtherLists(control);
          UpdateButtons();
        }
        return 0;
      case kSearchButton:
        StartSearch();
        return 0;
      case kHardwareButton:
        ShowHardwareDialog(hwnd_, {exe_dir_});
        return 0;
      case kDownloadButton:
        StartDownload();
        return 0;
      case kSelectButton:
        SelectCurrent();
        return 0;
      default:
        return 0;
    }
  }

  const Item* Selected() const {
    const HWND active = ActiveList();
    if (active == nullptr) return nullptr;
    const auto& source = active == results_   ? remote_items_
                         : active == local_list_ ? local_items_
                                                 : recommendation_items_;
    const LRESULT index = SendMessageW(active, LB_GETCURSEL, 0, 0);
    if (index == LB_ERR || static_cast<size_t>(index) >= source.size()) {
      return nullptr;
    }
    return &source[static_cast<size_t>(index)];
  }

  HWND ActiveList() const {
    if (active_list_ == nullptr || !IsWindow(active_list_)) return nullptr;
    const LRESULT index = SendMessageW(active_list_, LB_GETCURSEL, 0, 0);
    return index == LB_ERR ? nullptr : active_list_;
  }

  void UpdateButtons() {
    const Item* item = Selected();
    const bool enabled = item != nullptr && !worker_.joinable();
    const bool download = enabled && item != nullptr &&
                          item->kind != Item::Kind::Local;
    EnableWindow(download_button_, download ? TRUE : FALSE);
    EnableWindow(select_button_, enabled ? TRUE : FALSE);
  }

  void SetStatus(const std::string& text) {
    detail::SetTextUtf8(status_, text);
  }

  void SetBusy(bool busy) {
    EnableWindow(search_button_, busy ? FALSE : TRUE);
    EnableWindow(download_button_, busy ? FALSE : TRUE);
    EnableWindow(select_button_, busy ? FALSE : TRUE);
    if (!busy) UpdateButtons();
  }

  bool StartWorker(Operation operation, std::thread worker) {
    if (operation_ != Operation::None || worker_.joinable()) {
      log::Error("operacao anterior ainda ativa; ignorando nova worker");
      return false;
    }
    operation_ = operation;
    worker_ = std::move(worker);
    return true;
  }

  void PopulateRecommendations() {
    recommendation_items_.clear();
    for (const auto& rec : recommendations_) {
      std::string label = format::Recommendation(rec);
      if (config_.default_repo == rec.model.path) label += " (atual)";
      recommendation_items_.push_back(
          {Item::Kind::Recommendation, label, rec.model.path,
           format::Quant(rec.model.path)});
    }
    RefillList(list_, recommendation_items_);
    active_list_ = recommendation_items_.empty() ? nullptr : list_;
    if (active_list_ != nullptr) {
      SendMessageW(list_, LB_SETCURSEL, 0, 0);
    }
    UpdateButtons();
  }

  void PopulateLocalModels(bool may_activate = true) {
    local_items_.clear();
    std::filesystem::path dir(str::Utf8ToWide(config_.models_dir));
    if (dir.is_relative()) dir = exe_dir_ / dir;
    for (const auto& model : format::ListLocalModels(dir)) {
      std::error_code ec;
      std::filesystem::path rel =
          std::filesystem::relative(model.path, exe_dir_, ec);
      if (ec || rel.empty()) rel = model.path;
      const std::string path = format::PathToUtf8(rel);
      std::string label = format::LocalModelLine(model);
      if (config_.local_model == path) label += " (atual)";
      local_items_.push_back({Item::Kind::Local, label, path, {}});
    }
    RefillList(local_list_, local_items_);
    if (may_activate && recommendation_items_.empty() &&
        !local_items_.empty()) {
      active_list_ = local_list_;
      SendMessageW(local_list_, LB_SETCURSEL, 0, 0);
    }
    UpdateButtons();
  }

  void ClearOtherLists(HWND active) {
    for (const HWND other : {list_, local_list_, results_}) {
      if (other != nullptr && other != active) {
        SendMessageW(other, LB_SETCURSEL, static_cast<WPARAM>(-1), 0);
      }
    }
  }

  void RefillList(HWND target, const std::vector<Item>& source) {
    if (target == nullptr) return;
    SendMessageW(target, LB_RESETCONTENT, 0, 0);
    for (const auto& item : source) {
      const std::wstring text = str::Utf8ToWide(item.label);
      SendMessageW(target, LB_ADDSTRING, 0,
                   reinterpret_cast<LPARAM>(text.c_str()));
    }
  }

  void StartSearch() {
    const std::string query = detail::GetTextUtf8(search_edit_);
    if (query.empty()) {
      SetStatus("digite um termo para buscar no Hugging Face");
      return;
    }
    SetBusy(true);
    SetStatus("buscando modelos GGUF...");
    cancel_ = false;
    auto worker = std::thread([this, query] {
      auto payload = std::make_unique<SearchPayload>();
      payload->models = hf::SearchGguf(
          query, 20, [this] { return cancel_.load(); });
      if (cancel_) payload->error = "cancelado";
      Post(kSearchDone, std::move(payload));
    });
    if (!StartWorker(Operation::Search, std::move(worker))) SetBusy(false);
  }

  void StartDownload() {
    const Item* item = Selected();
    if (item == nullptr) {
      SetStatus("selecione um modelo primeiro");
      return;
    }
    if (item->kind == Item::Kind::Local) {
      SetStatus("modelo local ja esta em models/; use Selecionar");
      return;
    }
    const std::string repo = format::RepoId(item->repo);
    const std::string quant = format::Quant(item->repo);
    SetBusy(true);
    SetStatus("consultando arquivos GGUF de " + repo + "...");
    cancel_ = false;
    auto worker = std::thread([this, repo, quant] {
      auto payload = std::make_unique<TreePayload>();
      payload->repo = repo;
      payload->quant = quant;
      payload->files =
          hf::ListGgufFiles(repo, [this] { return cancel_.load(); });
      if (cancel_) payload->error = "cancelado";
      Post(kTreeDone, std::move(payload));
    });
    if (!StartWorker(Operation::Tree, std::move(worker))) SetBusy(false);
  }

  void StartFileDownload(const TreePayload& payload) {
    if (!payload.error.empty()) {
      SetStatus("consulta cancelada ou falha: " + payload.error);
      SetBusy(false);
      return;
    }
    const std::string file =
        format::PickGgufFile(payload.files, payload.quant);
    if (file.empty()) {
      SetStatus("nenhum arquivo GGUF compativel encontrado em " + payload.repo);
      SetBusy(false);
      return;
    }

    std::filesystem::path models_dir = config_.models_dir;
    if (models_dir.is_relative()) models_dir = exe_dir_ / models_dir;
    const auto dest = models_dir / format::FileName(file);
    const std::string url = hf::BuildResolveUrl(payload.repo, file);
    SetStatus("baixando " + file + "...");
    SendMessageW(progress_, PBM_SETPOS, 0, 0);

    auto worker = std::thread([this, url, dest, file] {
      hf::Downloader downloader;
      ULONGLONG last_post = 0;
      const bool ok = downloader.Fetch(
          url, dest,
          [this, &last_post](std::uint64_t done, std::uint64_t total) {
            const ULONGLONG now = GetTickCount64();
            if (now - last_post < 100) return;
            last_post = now;
            auto payload = std::make_unique<ProgressPayload>();
            payload->done = done;
            payload->total = total;
            Post(kProgress, std::move(payload));
          },
          [this] { return cancel_.load(); });

      auto payload = std::make_unique<DownloadPayload>();
      payload->ok = ok;
      payload->error = downloader.last_error();
      payload->file = file;
      Post(kDownloadDone, std::move(payload));
    });
    if (!StartWorker(Operation::Download, std::move(worker))) SetBusy(false);
  }

  void RefreshAfterSelection() {
    const HWND previous = active_list_;
    const LRESULT index =
        previous != nullptr ? SendMessageW(previous, LB_GETCURSEL, 0, 0)
                            : LB_ERR;
    PopulateRecommendations();
    PopulateLocalModels(false);
    if (previous != nullptr && index != LB_ERR) {
      active_list_ = previous;
      SendMessageW(previous, LB_SETCURSEL, static_cast<WPARAM>(index), 0);
    }
    ClearOtherLists(active_list_);
  }

  void SelectCurrent() {
    const Item* item = Selected();
    if (item == nullptr) {
      SetStatus("selecione um modelo primeiro");
      return;
    }
    const std::string repo = item->repo;
    const Item::Kind kind = item->kind;
    if (kind == Item::Kind::Local) {
      config_.local_model = repo;
      config_.default_repo.clear();
    } else {
      config_.local_model.clear();
      config_.default_repo = repo;
    }
    try {
      config_.Save(exe_dir_ / "config.json");
    } catch (const std::exception& e) {
      log::Error("config.json nao salvo: " + std::string(e.what()));
      SetStatus("modelo selecionado, mas config.json nao pôde ser salvo");
      return;
    }
    if (on_selected_) on_selected_(repo);
    RefreshAfterSelection();
    const std::string prefix =
        kind == Item::Kind::Local ? "modelo local: " : "modelo padrao: ";
    SetStatus(prefix + repo);
  }

  template <typename T>
  void Post(WPARAM code, std::unique_ptr<T> payload) {
    const HWND hwnd = hwnd_.load();
    if (hwnd == nullptr || !IsWindow(hwnd)) return;
    std::shared_ptr<void> keeper = std::shared_ptr<T>(payload.release());
    {
      std::lock_guard<std::mutex> lock(in_flight_mutex_);
      in_flight_.push_back(keeper);
    }
    if (PostMessageW(hwnd, kWorkMessage, code,
                     reinterpret_cast<LPARAM>(keeper.get()))) {
      return;
    }
    std::lock_guard<std::mutex> lock(in_flight_mutex_);
    in_flight_.erase(std::remove(in_flight_.begin(), in_flight_.end(), keeper),
                     in_flight_.end());
  }

  template <typename T>
  std::shared_ptr<T> Take(void* raw) {
    std::shared_ptr<void> keeper;
    {
      std::lock_guard<std::mutex> lock(in_flight_mutex_);
      const auto it =
          std::find_if(in_flight_.begin(), in_flight_.end(),
                       [raw](const std::shared_ptr<void>& item) {
                         return item.get() == raw;
                       });
      if (it == in_flight_.end()) return nullptr;
      keeper = *it;
      in_flight_.erase(it);
    }
    return std::static_pointer_cast<T>(keeper);
  }

  void OnWork(WPARAM code, LPARAM lparam) {
    const bool completed = code == kSearchDone || code == kTreeDone ||
                           code == kDownloadDone;
    if (completed) {
      if (worker_.joinable()) worker_.join();
      operation_ = Operation::None;
    }

    switch (code) {
      case kSearchDone: {
        auto payload =
            Take<SearchPayload>(reinterpret_cast<void*>(lparam));
        if (!payload) return;
        if (!payload->error.empty()) {
          SetStatus("busca " + payload->error);
          SetBusy(false);
          return;
        }
        remote_items_.clear();
        for (const auto& model : payload->models) {
          remote_items_.push_back({Item::Kind::Remote,
                                   format::RemoteModel(model), model.id, {}});
        }
        RefillList(results_, remote_items_);
        active_list_ = remote_items_.empty() ? nullptr : results_;
        if (active_list_ != nullptr) {
          SendMessageW(results_, LB_SETCURSEL, 0, 0);
        }
        ClearOtherLists(active_list_);
        SetStatus(std::to_string(remote_items_.size()) +
                  " resultados; selecione um para baixar");
        SetBusy(false);
        return;
      }
      case kTreeDone: {
        auto payload = Take<TreePayload>(reinterpret_cast<void*>(lparam));
        if (payload) StartFileDownload(*payload);
        return;
      }
      case kProgress: {
        auto payload =
            Take<ProgressPayload>(reinterpret_cast<void*>(lparam));
        if (!payload) return;
        SetStatus(format::Progress(payload->done, payload->total));
        if (payload->total > 0) {
          const double ratio =
              static_cast<double>(payload->done) /
              static_cast<double>(payload->total);
          const int percent = static_cast<int>(
              std::clamp(ratio * 100.0, 0.0, 100.0));
          SendMessageW(progress_, PBM_SETPOS,
                       static_cast<WPARAM>(percent), 0);
        }
        return;
      }
      case kDownloadDone: {
        auto payload =
            Take<DownloadPayload>(reinterpret_cast<void*>(lparam));
        if (!payload) return;
        if (payload->ok) {
          PopulateLocalModels(false);
          SetStatus("download concluido: " + payload->file +
                    " (use Selecionar para definir como padrao)");
          SendMessageW(progress_, PBM_SETPOS, 100, 0);
        } else {
          SetStatus("download falhou: " + payload->error);
        }
        SetBusy(false);
        return;
      }
      default:
        return;
    }
  }

  std::filesystem::path exe_dir_;
  Config config_;
  HardwareProfile hardware_;
  std::vector<Recommendation> recommendations_;
  std::string initial_query_;
  bool search_on_open_ = false;
  ModelsDialogOptions::OnSelectedFn on_selected_;
  std::vector<Item> recommendation_items_;
  std::vector<Item> local_items_;
  std::vector<Item> remote_items_;
  std::thread worker_;
  Operation operation_ = Operation::None;
  std::vector<std::shared_ptr<void>> in_flight_;
  std::mutex in_flight_mutex_;
  std::atomic<bool> cancel_{false};
  std::atomic<HWND> hwnd_{nullptr};
  HWND list_ = nullptr;
  HWND local_list_ = nullptr;
  HWND results_ = nullptr;
  HWND active_list_ = nullptr;
  HWND search_edit_ = nullptr;
  HWND search_button_ = nullptr;
  HWND status_ = nullptr;
  HWND progress_ = nullptr;
  HWND download_button_ = nullptr;
  HWND select_button_ = nullptr;
};

}  // namespace

void ShowModelsDialog(HWND parent, const ModelsDialogOptions& options) {
  auto state = std::make_unique<ModelsState>(options);
  HWND hwnd = nullptr;
  if (!detail::CreateHost(parent, state.get(), L"Modelos - llama_serve", 740,
                          480, &hwnd)) {
    return;
  }
  detail::RunModal(hwnd, parent);
}

}  // namespace llama_serve::tray::dialogs

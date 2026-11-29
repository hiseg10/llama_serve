#include "hf/downloader.hpp"

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

#include "hf/http_client.hpp"
#include "util/log.hpp"
#include "util/str.hpp"
#include "util/win32.hpp"

namespace llama_serve::hf {

namespace {

std::filesystem::path Sibling(const std::filesystem::path& dest,
                              const wchar_t* suffix) {
  return std::filesystem::path(dest.wstring() + suffix);
}

std::string ReadValidator(const std::filesystem::path& meta) {
  std::ifstream in(meta);
  std::string validator;
  std::getline(in, validator);
  return validator;
}

void WriteValidator(const std::filesystem::path& meta,
                    const std::string& validator) {
  std::ofstream out(meta, std::ios::trunc);
  out << validator;
  out.flush();
  if (!out) {
    log::Warn("nao foi possivel salvar o validador do download");
  }
}

std::string PathError(const std::error_code& ec) {
  return win32::ErrorMessage(static_cast<DWORD>(ec.value()));
}

bool ParseContentRange(const std::string& value, std::uint64_t* first,
                       std::uint64_t* last, std::uint64_t* total) {
  std::istringstream in(value);
  std::string unit;
  char dash = 0;
  char slash = 0;
  in >> unit >> *first >> dash >> *last >> slash >> *total;
  return unit == "bytes" && dash == '-' && slash == '/' && *last >= *first &&
         *total > *last;
}

}  // namespace

bool Downloader::Fetch(const std::string& url,
                       const std::filesystem::path& dest, ProgressFn progress,
                       CancelFn cancel) {
  last_error_.clear();
  const std::filesystem::path part = Sibling(dest, L".part");
  const std::filesystem::path meta = Sibling(dest, L".part.meta");
  std::error_code ec;

  std::uint64_t existing = 0;
  if (std::filesystem::exists(part, ec)) {
    existing = std::filesystem::file_size(part, ec);
    if (ec) {
      last_error_ = "falha ao medir .part: " + PathError(ec);
      return false;
    }
  }
  std::string validator = ReadValidator(meta);

  HttpClient client;
  client.OnHeaders([&](int, std::string_view etag,
                       std::string_view last_modified) {
    const std::string received =
        !etag.empty() ? std::string(etag) : std::string(last_modified);
    if (!received.empty()) WriteValidator(meta, received);
  });

  std::uint64_t done = 0;
  std::uint64_t total = 0;
  bool ok = false;
  bool resumed = false;

  if (existing > 0 && !validator.empty()) {
    ok = client.DownloadRange(url, part, existing, validator, &done, &total,
                              progress, cancel);
    std::uint64_t first = 0;
    std::uint64_t last = 0;
    std::uint64_t full_size = 0;
    if (ok &&
        (client.last_status() != 206 ||
         !ParseContentRange(client.last_content_range(), &first, &last,
                            &full_size) ||
         first != existing || full_size <= existing ||
         last + 1 != full_size || (total > 0 && full_size != total))) {
      log::Warn("resume invalido; descartando .part");
      ok = false;
    }
    if (ok) resumed = true;
  }

  if (!ok && cancel && cancel()) {
    last_error_ = "download cancelado";
    return false;
  }

  if (!resumed) {
    if (existing > 0) {
      log::Warn("descartando .part sem validador valido");
    }
    std::filesystem::remove(part, ec);
    std::filesystem::remove(meta, ec);
    done = 0;
    total = 0;
    ok = client.Download(url, part, &done, &total, progress, cancel);
    if (!ok && cancel && cancel()) {
      last_error_ = "download cancelado";
      return false;
    }
  }

  if (!ok) {
    last_error_ = "download falhou: " + client.last_error();
    return false;
  }
  if (total == 0) {
    log::Warn("servidor nao informou Content-Length; tamanho nao validado");
  } else if (done != total) {
    last_error_ = "download incompleto: " + std::to_string(done) + "/" +
                  std::to_string(total);
    return false;
  }

  if (!MoveFileExW(part.wstring().c_str(), dest.wstring().c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    last_error_ = "falha ao renomear .part: " + win32::ErrorMessage();
    return false;
  }
  std::filesystem::remove(meta, ec);
  log::Info("download concluido: " + str::WideToUtf8(dest.filename().wstring()));
  return true;
}

}  // namespace llama_serve::hf

#include "catalog/recommender.hpp"

#include <algorithm>

namespace llama_serve {
namespace {

constexpr double kMb = 1024.0 * 1024.0;

double ModelBytes(const ModelEntry& model) {
  const double mb = model.q4k_mb > 0.0 ? model.q4k_mb : model.size_mb;
  return mb * kMb;
}

}  // namespace

Recommender::Recommender(double ram_headroom) : headroom_(ram_headroom) {
  if (headroom_ < 0.0) headroom_ = 0.0;
  if (headroom_ > 0.9) headroom_ = 0.9;
}

std::vector<Recommendation> Recommender::Recommend(
    const std::vector<ModelEntry>& models, const HardwareProfile& hw) const {
  const double usable =
      static_cast<double>(hw.available_ram_bytes) * (1.0 - headroom_);

  std::vector<Recommendation> out;
  out.reserve(models.size());

  for (const auto& model : models) {
    Recommendation rec;
    rec.model = model;
    const double bytes = ModelBytes(model);

    const bool fits_ram = bytes <= usable;
    // disk_free_bytes == 0 means "unknown" (e.g. tests) -> skip the check.
    const bool fits_disk =
        hw.disk_free_bytes == 0 || bytes <= static_cast<double>(hw.disk_free_bytes);

    if (fits_ram && fits_disk) {
      rec.fits = true;
      // Higher rating wins; slight penalty for larger models.
      rec.score = model.rating - (bytes / usable) * 0.5;
      rec.reason = "cabe na RAM (uso estimado " +
                   std::to_string(static_cast<long long>(bytes / kMb)) + " MB)";
    } else if (!fits_ram) {
      rec.fits = false;
      rec.score = 0.0;
      rec.reason = "excede a RAM disponivel (" +
                   std::to_string(static_cast<long long>(bytes / kMb)) +
                   " MB > " +
                   std::to_string(static_cast<long long>(usable / kMb)) + " MB)";
    } else {
      rec.fits = false;
      rec.score = 0.0;
      rec.reason = "excede o disco livre (" +
                   std::to_string(static_cast<long long>(bytes / kMb)) +
                   " MB > " +
                   std::to_string(static_cast<long long>(
                       static_cast<double>(hw.disk_free_bytes) / kMb)) +
                   " MB)";
    }
    out.push_back(std::move(rec));
  }

  std::stable_sort(out.begin(), out.end(),
                   [](const Recommendation& a, const Recommendation& b) {
                     if (a.score != b.score) return a.score > b.score;
                     return a.model.rating > b.model.rating;
                   });
  return out;
}

}  // namespace llama_serve

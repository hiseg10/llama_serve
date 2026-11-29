#pragma once

#include <string>
#include <vector>

#include "catalog/model_entry.hpp"
#include "hardware/hardware.hpp"

namespace llama_serve {

struct Recommendation {
  ModelEntry model;
  double score = 0.0;
  bool fits = false;      // fits into usable RAM at Q4_K_M
  std::string reason;     // human readable explanation (PT-BR friendly)
};

// Ranks catalog entries against the detected hardware.
// Usable RAM = available_ram * (1 - headroom).
class Recommender {
 public:
  explicit Recommender(double ram_headroom = 0.15);

  std::vector<Recommendation> Recommend(const std::vector<ModelEntry>& models,
                                        const HardwareProfile& hw) const;

 private:
  double headroom_;
};

}  // namespace llama_serve

#pragma once

#include <string>

namespace llama_serve {

// One entry of the local models catalog (data/models_catalog.json).
struct ModelEntry {
  std::string name;
  std::string path;  // HF repo id, possibly with ":QUANT" suffix
  std::string description;
  std::string category;
  double size_mb = 0.0;   // full-precision size (informational)
  double q4k_mb = 0.0;    // Q4_K_M size used for fitting decisions
  double rating = 0.0;    // community/curation rating 0..10
  int downloads = 0;      // popularity hint
};

}  // namespace llama_serve

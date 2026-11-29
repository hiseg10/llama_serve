#pragma once

#include <functional>

namespace llama_serve::hf {

// Return true to abort an in-flight HTTP operation.
using CancelFn = std::function<bool()>;

}  // namespace llama_serve::hf

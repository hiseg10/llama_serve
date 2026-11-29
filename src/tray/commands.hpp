#pragma once

namespace llama_serve::tray {

// Menu command ids (also posted as WM_COMMAND by the hidden window).
enum class Command : unsigned {
  Start = 1,
  Stop = 2,
  Status = 3,
  Models = 4,
  Exit = 5,
  Hardware = 6,
};

}  // namespace llama_serve::tray

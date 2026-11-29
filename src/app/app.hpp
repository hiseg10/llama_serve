#pragma once

#include <string>
#include <vector>

namespace llama_serve {

// Application entry: wires config, hardware, supervisor and the system tray.
class App {
 public:
  // args excludes the executable name. With no args the tray is shown;
  // "--status" prints the headless report, "--serve" runs the console loop
  // and "-h"/"--help" prints usage.
  int Run(const std::vector<std::string>& args);

 private:
  int RunTray();
  int RunHeadless();
  int RunServe();
  int PrintUsage() const;
};

}  // namespace llama_serve

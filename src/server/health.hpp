#pragma once

#include <string>

namespace llama_serve::health {

// Path polled by the supervisor (llama-server exposes GET /health).
std::string HealthPath();

// llama-server answers 2xx when the model is loaded and ready (503 while
// loading or when a previous server still owns the port).
bool IsHealthyStatus(int status);

// One-shot GET http://host:port/health with a short timeout (no proxy, no
// DNS surprises: host is an IP literal in our config). Returns true on 2xx.
// When false and error_out is given, it receives a UTF-8 reason.
bool Probe(const std::string& host, int port, int timeout_ms,
           std::string* error_out = nullptr);

}  // namespace llama_serve::health

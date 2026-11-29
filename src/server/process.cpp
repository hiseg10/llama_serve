#include "server/process.hpp"

#include <string>

#include "util/log.hpp"

namespace llama_serve {

ServerProcess::~ServerProcess() { Stop(); }

bool ServerProcess::Start(const std::wstring& cmd_line,
                          const std::wstring& work_dir) {
  Stop();

  job_.Reset(CreateJobObjectW(nullptr, nullptr));
  if (!job_.Valid()) {
    log::Error("CreateJobObjectW failed: " + win32::ErrorMessage());
    return false;
  }

  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  if (!SetInformationJobObject(job_.Get(), JobObjectExtendedLimitInformation,
                               &limits, sizeof(limits))) {
    log::Error("SetInformationJobObject failed: " + win32::ErrorMessage());
    job_.Reset();
    return false;
  }

  // CreateProcessW may write into the command line buffer.
  std::wstring mutable_cmd = cmd_line;

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};

  const wchar_t* cwd = work_dir.empty() ? nullptr : work_dir.c_str();
  if (!CreateProcessW(nullptr, mutable_cmd.data(), nullptr, nullptr, FALSE,
                      CREATE_SUSPENDED, nullptr, cwd, &si, &pi)) {
    log::Error("CreateProcessW failed: " + win32::ErrorMessage());
    job_.Reset();
    return false;
  }
  process_.Reset(pi.hProcess);
  win32::Handle main_thread(pi.hThread);

  // Assign before resuming so no child can escape the job.
  if (!AssignProcessToJobObject(job_.Get(), process_.Get())) {
    log::Error("AssignProcessToJobObject failed: " + win32::ErrorMessage());
    TerminateProcess(process_.Get(), 1);
    WaitForSingleObject(process_.Get(), 3000);
    process_.Reset();
    job_.Reset();
    return false;
  }

  if (ResumeThread(main_thread.Get()) == static_cast<DWORD>(-1)) {
    log::Error("ResumeThread failed: " + win32::ErrorMessage());
    Stop();
    return false;
  }

  log::Info("llama.exe started (pid " +
            std::to_string(GetProcessId(process_.Get())) + ")");
  return true;
}

void ServerProcess::Stop() {
  if (job_.Valid()) {
    if (!TerminateJobObject(job_.Get(), 1)) {
      log::Warn("TerminateJobObject failed: " + win32::ErrorMessage());
    }
  } else if (process_.Valid()) {
    TerminateProcess(process_.Get(), 1);
  }
  if (process_.Valid()) {
    WaitForSingleObject(process_.Get(), 3000);
  }
  process_.Reset();
  job_.Reset();
}

bool ServerProcess::Running() const {
  if (!process_.Valid()) return false;
  DWORD code = 0;
  if (!GetExitCodeProcess(process_.Get(), &code)) return false;
  return code == STILL_ACTIVE;
}

unsigned long ServerProcess::ExitCode() const {
  if (!process_.Valid()) return static_cast<unsigned long>(-1);
  DWORD code = 0;
  if (!GetExitCodeProcess(process_.Get(), &code)) return static_cast<unsigned long>(-1);
  return code;
}

}  // namespace llama_serve

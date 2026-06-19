#include <csignal>
#include <iostream>
#include <string>

#include "daemon/logger.h"
#include "daemon/shazam_client.h"
#include "daemon/socket_server.h"

namespace {
const char* const kDefaultSocketPath = "/tmp/autostream-vibra.sock";
const char* const kDefaultLogLevel = "info";

struct Options {
  std::string socket_path = kDefaultSocketPath;
  std::string log_level = kDefaultLogLevel;
};

Options ParseOptions(int argc, char** argv) {
  Options options;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--socket") {
      options.socket_path = argv[i + 1];
      ++i;
    } else if (std::string(argv[i]) == "--log-level") {
      options.log_level = argv[i + 1];
      ++i;
    }
  }
  return options;
}

void HandleSignal(int) {
  vibra::SocketServer::RequestStop();
}

void InstallSignalHandlers() {
  std::signal(SIGINT, HandleSignal);
  std::signal(SIGTERM, HandleSignal);
}
}  // namespace

int main(int argc, char** argv) {
  const Options options = ParseOptions(argc, argv);
  if (!vibra::SetLogLevelFromString(options.log_level)) {
    vibra::SetLogLevel(vibra::LogLevel::kInfo);
    VIBRA_LOG(vibra::LogLevel::kWarn,
              "unknown log level '" << options.log_level
                                    << "', using info");
  }
  InstallSignalHandlers();

  const vibra::ShazamClient client;
  vibra::SocketServer server(
      options.socket_path,
      [&client](const vibra::Fingerprint& fingerprint) {
        const vibra::ShazamRequest request = client.BuildRequest(fingerprint);
        return client.PerformRequest(request);
      });

  VIBRA_LOG(vibra::LogLevel::kInfo,
            "autostream-vibra " << VIBRA_VERSION << " starting");
  VIBRA_LOG(vibra::LogLevel::kDebug,
            "configured socket_path=" << options.socket_path
                                      << " log_level="
                                      << vibra::LogLevelName(
                                             vibra::GetLogLevel()));
  return server.Run();
}

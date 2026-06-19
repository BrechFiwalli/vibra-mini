#include <iostream>
#include <csignal>
#include <string>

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
  InstallSignalHandlers();

  const vibra::ShazamClient client;
  vibra::SocketServer server(
      options.socket_path,
      [&client](const vibra::ShazamRequest& request) {
        return client.PerformRequest(request);
      });

  std::cerr << "autostream-vibra " << VIBRA_VERSION << " listening on "
            << options.socket_path << " log_level=" << options.log_level
            << '\n';
  return server.Run();
}

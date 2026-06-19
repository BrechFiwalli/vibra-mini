#include <iostream>
#include <string>

#include "daemon/shazam_client.h"
#include "daemon/socket_server.h"

namespace {
const char* const kDefaultSocketPath = "/tmp/autostream-vibra.sock";

std::string ParseSocketPath(int argc, char** argv) {
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--socket") {
      return argv[i + 1];
    }
  }
  return kDefaultSocketPath;
}
}  // namespace

int main(int argc, char** argv) {
  const std::string socket_path = ParseSocketPath(argc, argv);
  const vibra::ShazamClient client;
  vibra::SocketServer server(
      socket_path,
      [&client](const vibra::ShazamRequest& request) {
        return client.PerformRequest(request);
      });

  std::cerr << "autostream-vibra listening on " << socket_path << '\n';
  return server.Run();
}

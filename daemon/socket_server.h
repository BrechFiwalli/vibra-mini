#ifndef DAEMON_SOCKET_SERVER_H_
#define DAEMON_SOCKET_SERVER_H_

#include <string>

#include "daemon/protocol.h"

namespace vibra {

class SocketServer {
 public:
  SocketServer(const std::string& socket_path, ShazamLookup lookup);
  int Run();
  static void RequestStop();

 private:
  bool BindAndListen();
  void AcceptLoop();
  void ProcessClient(int client_fd) const;
  bool ReadRequestLine(int client_fd, std::string* line) const;
  bool ReadPayload(int client_fd, std::size_t bytes, std::string* payload) const;
  void WriteResponse(int client_fd, const ProtocolResponse& response) const;
  void CloseServerSocket();
  static bool ShouldStop();

  std::string socket_path_;
  VibraProtocol protocol_;
  int server_fd_ = -1;
};

}  // namespace vibra

#endif  // DAEMON_SOCKET_SERVER_H_

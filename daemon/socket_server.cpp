#include "daemon/socket_server.h"

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <iostream>
#include <string>

namespace vibra {
namespace {
constexpr int kListenBacklog = 1;
constexpr int kIdleClientTimeoutSeconds = 30;
volatile std::sig_atomic_t g_stop_requested = 0;
}  // namespace

SocketServer::SocketServer(const std::string& socket_path, ShazamLookup lookup)
    : socket_path_(socket_path), protocol_(lookup) {}

int SocketServer::Run() {
  if (!BindAndListen()) {
    return 1;
  }
  AcceptLoop();
  CloseServerSocket();
  return 0;
}

void SocketServer::RequestStop() { g_stop_requested = 1; }

bool SocketServer::BindAndListen() {
  server_fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
  if (server_fd_ < 0) {
    std::cerr << "socket failed: " << std::strerror(errno) << '\n';
    return false;
  }

  sockaddr_un address = {};
  address.sun_family = AF_UNIX;
  if (socket_path_.size() >= sizeof(address.sun_path)) {
    std::cerr << "socket path too long: " << socket_path_ << '\n';
    CloseServerSocket();
    return false;
  }
  std::strncpy(address.sun_path, socket_path_.c_str(),
               sizeof(address.sun_path) - 1);

  unlink(socket_path_.c_str());
  if (bind(server_fd_, reinterpret_cast<sockaddr*>(&address),
           sizeof(address)) < 0) {
    std::cerr << "bind failed: " << std::strerror(errno) << '\n';
    CloseServerSocket();
    return false;
  }
  chmod(socket_path_.c_str(), 0600);

  if (listen(server_fd_, kListenBacklog) < 0) {
    std::cerr << "listen failed: " << std::strerror(errno) << '\n';
    CloseServerSocket();
    return false;
  }
  return true;
}

void SocketServer::AcceptLoop() {
  while (!ShouldStop()) {
    const int client_fd = accept(server_fd_, nullptr, nullptr);
    if (client_fd < 0) {
      if (errno == EINTR) {
        continue;
      }
      std::cerr << "accept failed: " << std::strerror(errno) << '\n';
      return;
    }
    ProcessClient(client_fd);
    close(client_fd);
  }
}

void SocketServer::ProcessClient(int client_fd) const {
  timeval timeout = {};
  timeout.tv_sec = kIdleClientTimeoutSeconds;
  timeout.tv_usec = 0;
  setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

  while (!ShouldStop()) {
    std::string line;
    if (!ReadRequestLine(client_fd, &line)) {
      return;
    }

    std::string payload;
    std::size_t payload_bytes = 0;
    if (protocol_.ExpectedPayloadBytes(line, &payload_bytes) &&
        !ReadPayload(client_fd, payload_bytes, &payload)) {
      return;
    }

    const ProtocolResponse response = protocol_.HandleRequest(line, payload);
    WriteResponse(client_fd, response);
    if (response.close_connection) {
      return;
    }
  }
}

bool SocketServer::ReadRequestLine(int client_fd, std::string* line) const {
  line->clear();
  char ch = '\0';
  while (line->size() <= kMaxRequestLineBytes) {
    const ssize_t bytes = recv(client_fd, &ch, 1, 0);
    if (bytes <= 0) {
      return false;
    }
    if (ch == '\n') {
      return true;
    }
    line->push_back(ch);
  }

  const ProtocolResponse response = protocol_.HandleRequest(*line, "");
  WriteResponse(client_fd, response);
  return false;
}

bool SocketServer::ReadPayload(int client_fd, std::size_t bytes,
                               std::string* payload) const {
  payload->assign(bytes, '\0');
  std::size_t offset = 0;
  while (offset < bytes) {
    const ssize_t received =
        recv(client_fd, &(*payload)[offset], bytes - offset, 0);
    if (received <= 0) {
      return false;
    }
    offset += static_cast<std::size_t>(received);
  }
  return true;
}

void SocketServer::WriteResponse(int client_fd,
                                 const ProtocolResponse& response) const {
  std::size_t offset = 0;
  while (offset < response.bytes.size()) {
    const ssize_t sent =
        send(client_fd, response.bytes.data() + offset,
             response.bytes.size() - offset, 0);
    if (sent <= 0) {
      return;
    }
    offset += static_cast<std::size_t>(sent);
  }
}

void SocketServer::CloseServerSocket() {
  if (server_fd_ >= 0) {
    close(server_fd_);
    server_fd_ = -1;
  }
  unlink(socket_path_.c_str());
}

bool SocketServer::ShouldStop() { return g_stop_requested != 0; }

}  // namespace vibra

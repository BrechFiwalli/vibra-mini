#include "daemon/socket_server.h"

#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <string>

#include "daemon/logger.h"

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
  VIBRA_LOG(LogLevel::kInfo, "daemon listening on " << socket_path_);
  AcceptLoop();
  CloseServerSocket();
  VIBRA_LOG(LogLevel::kInfo, "daemon stopped");
  return 0;
}

void SocketServer::RequestStop() { g_stop_requested = 1; }

bool SocketServer::BindAndListen() {
  server_fd_ = socket(AF_UNIX, SOCK_STREAM, 0);
  if (server_fd_ < 0) {
    VIBRA_LOG(LogLevel::kError, "socket failed: " << std::strerror(errno));
    return false;
  }
  VIBRA_LOG(LogLevel::kDebug, "server socket created fd=" << server_fd_);

  sockaddr_un address = {};
  address.sun_family = AF_UNIX;
  if (socket_path_.size() >= sizeof(address.sun_path)) {
    VIBRA_LOG(LogLevel::kError, "socket path too long: " << socket_path_);
    CloseServerSocket();
    return false;
  }
  std::strncpy(address.sun_path, socket_path_.c_str(),
               sizeof(address.sun_path) - 1);

  VIBRA_LOG(LogLevel::kDebug, "unlinking stale socket path " << socket_path_);
  unlink(socket_path_.c_str());
  if (bind(server_fd_, reinterpret_cast<sockaddr*>(&address),
           sizeof(address)) < 0) {
    VIBRA_LOG(LogLevel::kError, "bind failed: " << std::strerror(errno));
    CloseServerSocket();
    return false;
  }
  VIBRA_LOG(LogLevel::kDebug, "socket bound");
  chmod(socket_path_.c_str(), 0600);
  VIBRA_LOG(LogLevel::kDebug, "socket permissions set to 0600");

  if (listen(server_fd_, kListenBacklog) < 0) {
    VIBRA_LOG(LogLevel::kError, "listen failed: " << std::strerror(errno));
    CloseServerSocket();
    return false;
  }
  VIBRA_LOG(LogLevel::kDebug, "socket listen backlog=" << kListenBacklog);
  return true;
}

void SocketServer::AcceptLoop() {
  VIBRA_LOG(LogLevel::kDebug, "entering accept loop");
  while (!ShouldStop()) {
    const int client_fd = accept(server_fd_, nullptr, nullptr);
    if (client_fd < 0) {
      if (errno == EINTR) {
        VIBRA_LOG(LogLevel::kSpam, "accept interrupted by signal");
        continue;
      }
      VIBRA_LOG(LogLevel::kError, "accept failed: " << std::strerror(errno));
      return;
    }
    VIBRA_LOG(LogLevel::kDebug, "client accepted fd=" << client_fd);
    ProcessClient(client_fd);
    VIBRA_LOG(LogLevel::kDebug, "client closing fd=" << client_fd);
    close(client_fd);
  }
  VIBRA_LOG(LogLevel::kDebug, "leaving accept loop");
}

void SocketServer::ProcessClient(int client_fd) const {
  timeval timeout = {};
  timeout.tv_sec = kIdleClientTimeoutSeconds;
  timeout.tv_usec = 0;
  if (setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout,
                 sizeof(timeout)) < 0) {
    VIBRA_LOG(LogLevel::kWarn,
              "failed to set client receive timeout: " << std::strerror(errno)
                                                       << "; closing client");
    return;
  }
  VIBRA_LOG(LogLevel::kDebug,
            "client receive timeout seconds=" << kIdleClientTimeoutSeconds);

  while (!ShouldStop()) {
    std::string line;
    if (!ReadRequestLine(client_fd, &line)) {
      VIBRA_LOG(LogLevel::kDebug, "client disconnected before request line");
      return;
    }
    VIBRA_LOG(LogLevel::kSpam, "request line bytes=" << line.size());

    std::string payload;
    std::size_t payload_bytes = 0;
    if (protocol_.ExpectedPayloadBytes(line, &payload_bytes) &&
        !ReadPayload(client_fd, payload_bytes, &payload)) {
      VIBRA_LOG(LogLevel::kDebug,
                "client disconnected during payload bytes_expected="
                    << payload_bytes);
      return;
    }
    if (payload_bytes > 0) {
      VIBRA_LOG(LogLevel::kSpam,
                "payload received bytes=" << payload.size());
    }

    const ProtocolResponse response = protocol_.HandleRequest(line, payload);
    VIBRA_LOG(LogLevel::kSpam,
              "response bytes=" << response.bytes.size()
                                << " close_connection="
                                << response.close_connection);
    WriteResponse(client_fd, response);
    if (response.close_connection) {
      VIBRA_LOG(LogLevel::kDebug, "protocol requested client close");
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
      VIBRA_LOG(LogLevel::kSpam, "request-line recv returned " << bytes);
      return false;
    }
    if (ch == '\n') {
      VIBRA_LOG(LogLevel::kSpam,
                "request-line newline after bytes=" << line->size());
      return true;
    }
    line->push_back(ch);
  }

  VIBRA_LOG(LogLevel::kDebug, "request line exceeded maximum length");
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
      VIBRA_LOG(LogLevel::kSpam,
                "payload recv returned " << received << " after bytes="
                                         << offset);
      return false;
    }
    offset += static_cast<std::size_t>(received);
    VIBRA_LOG(LogLevel::kSpam,
              "payload read progress bytes=" << offset << "/" << bytes);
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
      VIBRA_LOG(LogLevel::kSpam, "response send returned " << sent);
      return;
    }
    offset += static_cast<std::size_t>(sent);
    VIBRA_LOG(LogLevel::kSpam,
              "response write progress bytes=" << offset << "/"
                                               << response.bytes.size());
  }
}

void SocketServer::CloseServerSocket() {
  if (server_fd_ >= 0) {
    VIBRA_LOG(LogLevel::kDebug, "closing server socket fd=" << server_fd_);
    close(server_fd_);
    server_fd_ = -1;
  }
  VIBRA_LOG(LogLevel::kDebug, "unlinking socket path " << socket_path_);
  unlink(socket_path_.c_str());
}

bool SocketServer::ShouldStop() { return g_stop_requested != 0; }

}  // namespace vibra

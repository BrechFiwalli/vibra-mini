#ifndef DAEMON_PROTOCOL_H_
#define DAEMON_PROTOCOL_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "daemon/recognition.h"

namespace vibra {

constexpr std::size_t kMaxRequestLineBytes = 256;
constexpr std::uint32_t kProtocolSampleRate = 16000;
constexpr std::uint32_t kMinRecognizeFrames = kProtocolSampleRate * 5;
constexpr std::uint32_t kMaxRecognizeFrames = kProtocolSampleRate * 20;

struct ProtocolResponse {
  std::string bytes;
  bool close_connection = false;

  ProtocolResponse() = default;
  ProtocolResponse(std::string b, bool c)
      : bytes(std::move(b)), close_connection(c) {}
};

class VibraProtocol {
 public:
  explicit VibraProtocol(ShazamLookup lookup);

  ProtocolResponse HandleRequest(const std::string& request_line,
                                 const std::string& payload) const;
  bool ExpectedPayloadBytes(const std::string& request_line,
                            std::size_t* payload_bytes) const;

 private:
  ProtocolResponse HandlePing() const;
  ProtocolResponse HandleRecognize(const std::string& request_line,
                                   const std::string& payload) const;

  ShazamLookup lookup_;
};

}  // namespace vibra

#endif  // DAEMON_PROTOCOL_H_

#ifndef DAEMON_RECOGNITION_H_
#define DAEMON_RECOGNITION_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "fingerprint.h"
#include "daemon/shazam_client.h"

namespace vibra {

struct RecognitionResult {
  bool ok = false;
  bool matched = false;
  std::string title;
  std::string artist;
  std::string artwork_url;
  std::string track_id;
  std::string album;
  double offset_s = -1.0;
  std::string error;
  int http_status = 0;
};

using ShazamLookup = std::function<std::string(const Fingerprint&)>;

RecognitionResult recognize_low_quality_pcm(const std::int16_t* samples,
                                            std::size_t sample_count,
                                            const ShazamLookup& lookup);

}  // namespace vibra

#endif  // DAEMON_RECOGNITION_H_

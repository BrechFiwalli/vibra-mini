#ifndef LIB_AUDIO_LOW_QUALITY_TRACK_H_
#define LIB_AUDIO_LOW_QUALITY_TRACK_H_

#include <cstdint>

#include <vector>

namespace vibra {

using LowQualitySample = std::int16_t;
using LowQualityTrack = std::vector<LowQualitySample>;

constexpr std::uint32_t kLowQualitySampleRate = 16000;

}  // namespace vibra

#endif  // LIB_AUDIO_LOW_QUALITY_TRACK_H_

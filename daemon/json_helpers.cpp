#include "daemon/json_helpers.h"

#include <cctype>
#include <limits>
#include <sstream>

#include "daemon/logger.h"

#ifdef VIBRA_HAVE_JSON_C
#include <json-c/json.h>
#endif

namespace vibra {
namespace {

std::string BuildJsonStringField(const std::string& name,
                                 const std::string& value) {
  return "\"" + name + "\":\"" + JsonEscape(value) + "\"";
}

#ifndef VIBRA_HAVE_JSON_C
bool ExtractUintField(const std::string& json, const std::string& field,
                      std::uint32_t* out) {
  const std::string quoted_field = "\"" + field + "\"";
  const std::size_t field_pos = json.find(quoted_field);
  if (field_pos == std::string::npos) {
    return false;
  }

  const std::size_t colon_pos = json.find(':', field_pos + quoted_field.size());
  if (colon_pos == std::string::npos) {
    return false;
  }

  std::size_t value_pos = colon_pos + 1;
  while (value_pos < json.size() &&
         std::isspace(static_cast<unsigned char>(json[value_pos]))) {
    ++value_pos;
  }
  if (value_pos >= json.size() ||
      !std::isdigit(static_cast<unsigned char>(json[value_pos]))) {
    return false;
  }

  unsigned long value = 0;
  while (value_pos < json.size() &&
         std::isdigit(static_cast<unsigned char>(json[value_pos]))) {
    value = value * 10 + static_cast<unsigned long>(json[value_pos] - '0');
    if (value > std::numeric_limits<std::uint32_t>::max()) {
      return false;
    }
    ++value_pos;
  }

  *out = static_cast<std::uint32_t>(value);
  return true;
}

std::string ExtractStringField(const std::string& json,
                               const std::string& field) {
  const std::string quoted_field = "\"" + field + "\"";
  const std::size_t field_pos = json.find(quoted_field);
  if (field_pos == std::string::npos) {
    return "";
  }

  const std::size_t colon_pos = json.find(':', field_pos + quoted_field.size());
  if (colon_pos == std::string::npos) {
    return "";
  }

  std::size_t value_pos = colon_pos + 1;
  while (value_pos < json.size() &&
         std::isspace(static_cast<unsigned char>(json[value_pos]))) {
    ++value_pos;
  }
  if (value_pos >= json.size() || json[value_pos] != '"') {
    return "";
  }
  ++value_pos;

  std::string value;
  bool escaped = false;
  for (; value_pos < json.size(); ++value_pos) {
    const char ch = json[value_pos];
    if (escaped) {
      value.push_back(ch);
      escaped = false;
    } else if (ch == '\\') {
      escaped = true;
    } else if (ch == '"') {
      return value;
    } else {
      value.push_back(ch);
    }
  }
  return "";
}

bool LooksLikeJsonObject(const std::string& json) {
  std::size_t pos = 0;
  while (pos < json.size() &&
         std::isspace(static_cast<unsigned char>(json[pos]))) {
    ++pos;
  }
  if (pos >= json.size() || json[pos] != '{') {
    return false;
  }

  std::size_t end = json.size();
  while (end > pos &&
         std::isspace(static_cast<unsigned char>(json[end - 1]))) {
    --end;
  }
  return end > pos && json[end - 1] == '}';
}
#endif

}  // namespace

std::string JsonEscape(const std::string& value) {
  std::ostringstream out;
  for (const char ch : value) {
    switch (ch) {
      case '\\':
        out << "\\\\";
        break;
      case '"':
        out << "\\\"";
        break;
      case '\n':
        out << "\\n";
        break;
      case '\r':
        out << "\\r";
        break;
      case '\t':
        out << "\\t";
        break;
      default:
        out << ch;
        break;
    }
  }
  return out.str();
}

std::string BuildMatchedResponse(const ShazamTrack& track) {
  std::string json = "{\"ok\":true,\"matched\":true,";
  json += BuildJsonStringField("title", track.title);
  json += ",";
  json += BuildJsonStringField("artist", track.artist);
  json += ",";
  json += BuildJsonStringField("artwork_url", track.artwork_url);
  json += "}";
  return json;
}

std::string BuildNoMatchResponse() { return "{\"ok\":true,\"matched\":false}"; }

std::string BuildErrorResponse(const std::string& error) {
  return "{\"ok\":false," + BuildJsonStringField("error", error) + "}";
}

ProtocolRequestType ParseProtocolRequestType(const std::string& request) {
#ifdef VIBRA_HAVE_JSON_C
  json_object* root = json_tokener_parse(request.c_str());
  if (root == nullptr || json_object_get_type(root) != json_type_object) {
    if (root != nullptr) {
      json_object_put(root);
    }
    VIBRA_LOG(LogLevel::kDebug, "protocol request JSON parse failed");
    return ProtocolRequestType::kInvalid;
  }

  ProtocolRequestType type = ProtocolRequestType::kInvalid;
  json_object* value = nullptr;
  if (json_object_object_get_ex(root, "type", &value) &&
      json_object_get_type(value) == json_type_string) {
    const std::string type_name = json_object_get_string(value);
    if (type_name == "ping") {
      type = ProtocolRequestType::kPing;
    } else if (type_name == "recognize") {
      type = ProtocolRequestType::kRecognize;
    }
  }
  json_object_put(root);
  VIBRA_LOG(LogLevel::kSpam,
            "protocol request parsed type=" << static_cast<int>(type));
  return type;
#else
  if (!LooksLikeJsonObject(request)) {
    VIBRA_LOG(LogLevel::kDebug, "protocol request fallback parse failed");
    return ProtocolRequestType::kInvalid;
  }
  const std::string type = ExtractStringField(request, "type");
  if (type == "ping") {
    return ProtocolRequestType::kPing;
  }
  if (type == "recognize") {
    return ProtocolRequestType::kRecognize;
  }
  VIBRA_LOG(LogLevel::kSpam, "protocol request type not recognized");
  return ProtocolRequestType::kInvalid;
#endif
}

bool ParseRecognizeRequestFields(const std::string& request,
                                 RecognizeRequestFields* fields) {
  if (fields == nullptr) {
    VIBRA_LOG(LogLevel::kDebug, "recognize field parse called with null output");
    return false;
  }

#ifdef VIBRA_HAVE_JSON_C
  json_object* root = json_tokener_parse(request.c_str());
  if (root == nullptr || json_object_get_type(root) != json_type_object) {
    if (root != nullptr) {
      json_object_put(root);
    }
    VIBRA_LOG(LogLevel::kDebug, "recognize request JSON parse failed");
    return false;
  }

  bool ok = false;
  int parsed_value = 0;
  json_object* value = nullptr;
  if (json_object_object_get_ex(root, "type", &value) &&
      json_object_get_type(value) == json_type_string &&
      std::string(json_object_get_string(value)) == "recognize" &&
      json_object_object_get_ex(root, "frames", &value) &&
      json_object_get_type(value) == json_type_int) {
    parsed_value = json_object_get_int(value);
    if (parsed_value < 0) {
      json_object_put(root);
      return false;
    }
    fields->frames = static_cast<std::uint32_t>(parsed_value);
    ok = json_object_object_get_ex(root, "rate", &value) &&
         json_object_get_type(value) == json_type_int;
    if (ok) {
      parsed_value = json_object_get_int(value);
      if (parsed_value < 0) {
        json_object_put(root);
        return false;
      }
      fields->rate = static_cast<std::uint32_t>(parsed_value);
    }
    ok = ok && json_object_object_get_ex(root, "channels", &value) &&
         json_object_get_type(value) == json_type_int;
    if (ok) {
      parsed_value = json_object_get_int(value);
      if (parsed_value < 0) {
        json_object_put(root);
        return false;
      }
      fields->channels = static_cast<std::uint32_t>(parsed_value);
    }
    ok = ok && json_object_object_get_ex(root, "bits", &value) &&
         json_object_get_type(value) == json_type_int;
    if (ok) {
      parsed_value = json_object_get_int(value);
      if (parsed_value < 0) {
        json_object_put(root);
        return false;
      }
      fields->bits = static_cast<std::uint32_t>(parsed_value);
    }
  }

  json_object_put(root);
  VIBRA_LOG(LogLevel::kSpam, "recognize fields parse ok=" << ok);
  return ok;
#else
  if (ParseProtocolRequestType(request) != ProtocolRequestType::kRecognize) {
    VIBRA_LOG(LogLevel::kSpam, "recognize fallback parse saw non-recognize");
    return false;
  }
  const bool ok = ExtractUintField(request, "frames", &fields->frames) &&
                  ExtractUintField(request, "rate", &fields->rate) &&
                  ExtractUintField(request, "channels", &fields->channels) &&
                  ExtractUintField(request, "bits", &fields->bits);
  VIBRA_LOG(LogLevel::kSpam, "recognize fallback fields parse ok=" << ok);
  return ok;
#endif
}

ShazamParseResult ParseShazamResponse(const std::string& response) {
#ifdef VIBRA_HAVE_JSON_C
  json_object* root = json_tokener_parse(response.c_str());
  if (root == nullptr) {
    VIBRA_LOG(LogLevel::kDebug, "Shazam response JSON parse failed");
    return {ShazamParseStatus::kParseError, {}};
  }

  json_object* track = nullptr;
  if (!json_object_object_get_ex(root, "track", &track) ||
      json_object_get_type(track) != json_type_object) {
    json_object_put(root);
    VIBRA_LOG(LogLevel::kDebug, "Shazam response has no track");
    return {ShazamParseStatus::kNoMatch, {}};
  }

  ShazamTrack normalized;
  json_object* value = nullptr;
  if (json_object_object_get_ex(track, "title", &value) &&
      json_object_get_type(value) == json_type_string) {
    normalized.title = json_object_get_string(value);
  }
  if (json_object_object_get_ex(track, "subtitle", &value) &&
      json_object_get_type(value) == json_type_string) {
    normalized.artist = json_object_get_string(value);
  }

  json_object* images = nullptr;
  if (json_object_object_get_ex(track, "images", &images) &&
      json_object_get_type(images) == json_type_object &&
      json_object_object_get_ex(images, "coverart", &value) &&
      json_object_get_type(value) == json_type_string) {
    normalized.artwork_url = json_object_get_string(value);
  }

  json_object_put(root);
  VIBRA_LOG(LogLevel::kDebug, "Shazam response normalized as match");
  return {ShazamParseStatus::kMatched, normalized};
#else
  if (!LooksLikeJsonObject(response)) {
    VIBRA_LOG(LogLevel::kDebug, "Shazam response fallback parse failed");
    return {ShazamParseStatus::kParseError, {}};
  }
  if (response.find("\"track\"") == std::string::npos) {
    VIBRA_LOG(LogLevel::kDebug, "Shazam response fallback has no track");
    return {ShazamParseStatus::kNoMatch, {}};
  }

  ShazamTrack normalized;
  normalized.title = ExtractStringField(response, "title");
  normalized.artist = ExtractStringField(response, "subtitle");
  normalized.artwork_url = ExtractStringField(response, "coverart");
  VIBRA_LOG(LogLevel::kDebug, "Shazam response fallback normalized as match");
  return {ShazamParseStatus::kMatched, normalized};
#endif
}

}  // namespace vibra

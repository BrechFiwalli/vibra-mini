#include "daemon/json_helpers.h"

#include <cctype>
#include <sstream>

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
  return pos < json.size() && json[pos] == '{';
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

ShazamParseResult ParseShazamResponse(const std::string& response) {
#ifdef VIBRA_HAVE_JSON_C
  json_object* root = json_tokener_parse(response.c_str());
  if (root == nullptr) {
    return {ShazamParseStatus::kParseError, {}};
  }

  json_object* track = nullptr;
  if (!json_object_object_get_ex(root, "track", &track) ||
      json_object_get_type(track) != json_type_object) {
    json_object_put(root);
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
  return {ShazamParseStatus::kMatched, normalized};
#else
  if (!LooksLikeJsonObject(response)) {
    return {ShazamParseStatus::kParseError, {}};
  }
  if (response.find("\"track\"") == std::string::npos) {
    return {ShazamParseStatus::kNoMatch, {}};
  }

  ShazamTrack normalized;
  normalized.title = ExtractStringField(response, "title");
  normalized.artist = ExtractStringField(response, "subtitle");
  normalized.artwork_url = ExtractStringField(response, "coverart");
  return {ShazamParseStatus::kMatched, normalized};
#endif
}

}  // namespace vibra

#include "MTConnectXml.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

namespace mtconnect {

const char* const PATH =
    "//DataItem[@type=\"EXECUTION\" or @type=\"CONTROLLER_MODE\" or @type=\"PART_COUNT\" or @type=\"PROGRAM\" or "
    "@type=\"PROGRAM_COMMENT\"]";

static const char* const TYPES[] = {"Execution", "ControllerMode", "PartCount", "Program", "ProgramComment"};

static const size_t NONE = std::string::npos;

static bool isType(const std::string& name) {
  for (const char* type : TYPES) {
    if (name == type) return true;
  }
  return false;
}

/** The value of name="..." in a tag, or "" if it isn't there. */
static std::string attribute(const std::string& tag, const char* name) {
  std::string key = std::string(name) + "=\"";
  for (size_t at = tag.find(key); at != NONE; at = tag.find(key, at + 1)) {
    if (at == 0 || !isspace((unsigned char)tag[at - 1])) continue;  // e.g. "sequence" inside "nextSequence"
    size_t start = at + key.size();
    size_t end = tag.find('"', start);
    if (end != NONE) return tag.substr(start, end - start);
  }
  return "";
}

static std::string trim(const std::string& text) {
  size_t start = text.find_first_not_of(" \t\r\n");
  if (start == NONE) return "";
  return text.substr(start, text.find_last_not_of(" \t\r\n") - start + 1);
}

static std::string decode(const std::string& text) {
  static const struct {
    const char* entity;
    char c;
  } ENTITIES[] = {{"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&amp;", '&'}};

  std::string out;
  for (size_t i = 0; i < text.size(); i++) {
    bool decoded = false;
    if (text[i] == '&') {
      for (const auto& e : ENTITIES) {
        if (text.compare(i, strlen(e.entity), e.entity) == 0) {
          out += e.c;
          i += strlen(e.entity) - 1;
          decoded = true;
          break;
        }
      }
    }
    if (!decoded) out += text[i];
  }
  return out;
}

static uint64_t toSequence(const std::string& text) {
  return strtoull(text.c_str(), nullptr, 10);
}

bool parseHeader(const std::string& xml, Header& header) {
  size_t start = xml.find("<Header");
  size_t end = xml.find('>', start);
  if (start == NONE || end == NONE) return false;
  std::string tag = xml.substr(start, end - start);

  header.instanceId = attribute(tag, "instanceId");
  header.nextSequence = toSequence(attribute(tag, "nextSequence"));
  header.lastSequence = toSequence(attribute(tag, "lastSequence"));
  return header.nextSequence > 0;
}

/** Read the observations between `from` and `to` (one DeviceStream). */
static void parseDevice(const std::string& xml, size_t from, size_t to, const std::string& device,
                        std::vector<Observation>& out) {
  for (size_t open = xml.find('<', from); open < to; open = xml.find('<', open + 1)) {
    size_t nameEnd = xml.find_first_of(" \t\r\n/>", open + 1);
    if (nameEnd >= to) break;
    std::string type = xml.substr(open + 1, nameEnd - open - 1);
    if (!isType(type)) continue;

    size_t tagEnd = xml.find('>', nameEnd);
    if (tagEnd >= to) break;
    std::string text;
    if (xml[tagEnd - 1] != '/') {  // not an empty element like <ProgramComment ... />
      size_t close = xml.find('<', tagEnd + 1);
      if (close >= to) break;
      text = xml.substr(tagEnd + 1, close - tagEnd - 1);
      open = close;
    }

    std::string tag = xml.substr(nameEnd, tagEnd - nameEnd);
    Observation o;
    o.device = device;
    o.type = type;
    o.dataItemId = attribute(tag, "dataItemId");
    o.subType = attribute(tag, "subType");
    o.sequence = toSequence(attribute(tag, "sequence"));
    o.value = decode(trim(text));
    out.push_back(o);
  }
}

std::vector<Observation> parseObservations(const std::string& xml) {
  std::vector<Observation> out;
  for (size_t start = xml.find("<DeviceStream"); start != NONE; start = xml.find("<DeviceStream", start + 1)) {
    size_t tagEnd = xml.find('>', start);
    size_t end = xml.find("</DeviceStream>", start);
    if (tagEnd == NONE || end == NONE) break;
    std::string device = attribute(xml.substr(start, tagEnd - start), "name");
    parseDevice(xml, tagEnd + 1, end, device, out);
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const Observation& a, const Observation& b) { return a.sequence < b.sequence; });
  return out;
}

}  // namespace mtconnect

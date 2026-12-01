#pragma once

// Minimal MTConnect XML reading, for the few observation types we use.

#include <cstdint>
#include <string>
#include <vector>

namespace mtconnect {

/** Agent query that returns only the data items we use. */
extern const char* const PATH;

struct Header {
  std::string instanceId;
  uint64_t nextSequence = 0;
  uint64_t lastSequence = 0;
};

struct Observation {
  std::string device;
  std::string type;  // Execution, ControllerMode, PartCount, Program or ProgramComment
  std::string dataItemId;
  std::string subType;
  uint64_t sequence = 0;
  std::string value;
};

/** Read the response header. False if the response is an MTConnectError (e.g. OUT_OF_RANGE). */
bool parseHeader(const std::string& xml, Header& header);

/** All observations of the types above, across devices, in the order they happened. */
std::vector<Observation> parseObservations(const std::string& xml);

}  // namespace mtconnect

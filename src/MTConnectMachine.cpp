#include "MTConnectMachine.h"

#include <cstdlib>

namespace mtconnect {

static bool isIgnoredSubType(const std::string& type, const std::string& subType) {
  static const struct {
    const char* type;
    std::vector<std::string> subTypes;
  } IGNORED[] = {
      {"PartCount", {"TARGET", "REMAINING", "BAD", "ABORTED", "FAILED"}},
      {"Program", {"ACTIVE", "SCHEDULE"}},  // prefer MAIN / no subType
      {"ProgramComment", {"ACTIVE"}},
  };
  for (const auto& ignored : IGNORED) {
    if (type != ignored.type) continue;
    for (const auto& s : ignored.subTypes) {
      if (s == subType) return true;
    }
  }
  return false;
}

void Machine::selectDataItems(const std::vector<Observation>& observations) {
  dataItems.clear();
  for (const auto& o : observations) {
    if (o.device != name || dataItems.count(o.type)) continue;
    if (!isIgnoredSubType(o.type, o.subType)) dataItems[o.type] = o.dataItemId;
  }
}

Execution Machine::state() const {
  if (execution.empty() || execution == "UNAVAILABLE") return Execution::UNKNOWN;
  bool running = execution == "ACTIVE" && (!automaticOnly || mode == "AUTOMATIC");
  return running ? Execution::RUNNING : Execution::STOPPED;
}

std::string Machine::program() const {
  if (programName.empty() || programComment.empty()) return programName + programComment;
  return programName + " - " + programComment;
}

int Machine::apply(const Observation& o, bool live) {
  auto followed = dataItems.find(o.type);
  if (followed == dataItems.end() || followed->second != o.dataItemId) return 0;

  if (o.type == "Program") {
    programName = o.value;
  } else if (o.type == "ProgramComment") {
    programComment = o.value;
  } else if (o.type == "ControllerMode") {
    mode = o.value;
  } else if (o.type == "Execution") {
    // No part counter: a completed program counts as one part
    bool completed = live && !dataItems.count("PartCount") && o.value == "PROGRAM_COMPLETED" &&
                     execution != "PROGRAM_COMPLETED";
    execution = o.value;
    return completed ? 1 : 0;
  } else if (o.type == "PartCount") {
    char* end = nullptr;
    long long count = strtoll(o.value.c_str(), &end, 10);
    if (o.value.empty() || *end != '\0') return 0;  // UNAVAILABLE
    bool hadCount = hasPartCount;
    long long previous = partCount;
    hasPartCount = true;
    partCount = count;
    if (!hadCount || count == previous) return 0;
    // Counter went down: it was reset, so everything since the reset is new
    return (int)(count > previous ? count - previous : count);
  }
  return 0;
}

}  // namespace mtconnect

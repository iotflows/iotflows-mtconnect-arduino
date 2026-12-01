#pragma once

// Tracks one MTConnect device: its execution state and the parts it makes.

#include <IoTFlowsDevice.h>  // Execution

#include <map>
#include <string>
#include <vector>

#include "MTConnectXml.h"

namespace mtconnect {

class Machine {
 public:
  Machine(const std::string& name, bool automaticOnly) : name(name), automaticOnly(automaticOnly) {}

  std::string name;
  bool automaticOnly;
  std::map<std::string, std::string> dataItems;  // type -> the dataItemId we follow
  std::string execution;                         // raw MTConnect value, e.g. ACTIVE, READY; "" = unknown
  std::string mode;
  std::string programName;
  std::string programComment;
  bool hasPartCount = false;
  long long partCount = 0;

  /** Follow the first data item of each type in a /current snapshot, skipping unwanted subTypes. */
  void selectDataItems(const std::vector<Observation>& observations);

  /** RUNNING, STOPPED or UNKNOWN. */
  Execution state() const;

  /** "program - comment", or "" if neither is known. */
  std::string program() const;

  /**
   * Apply one observation and return how many parts it completed.
   * `live` is false for /current snapshots, where a PROGRAM_COMPLETED may be old news.
   */
  int apply(const Observation& o, bool live);
};

}  // namespace mtconnect

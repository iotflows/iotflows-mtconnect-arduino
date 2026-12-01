#pragma once

#include <Arduino.h>
#include <IoTFlowsDevice.h>  // Execution

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "MTConnectMachine.h"
#include "MTConnectXml.h"

/**
 * Watches an MTConnect agent and reports each machine's execution state and the parts it makes.
 * Call loop() from your sketch's loop(); it polls the agent every interval (2 s by default).
 *
 * It reads /current once, then every change through /sample, so brief states between polls
 * (like a 0.25 s PROGRAM_COMPLETED) aren't missed.
 */
class MTConnectAgent {
 public:
  /** A machine's state changed. `execution` is the raw MTConnect value (e.g. ACTIVE), or "" if the agent is unreachable. */
  using ExecutionCallback = std::function<void(const String& device, Execution state, const String& execution)>;
  /** A machine made `count` parts. `program` is "program - comment", or "" if unknown. */
  using PartsCallback = std::function<void(const String& device, int count, const String& program)>;
  using ConnectCallback = std::function<void()>;
  using DisconnectCallback = std::function<void(const String& error)>;

  /** `url` is the agent, e.g. "http://192.168.1.50:5000". */
  explicit MTConnectAgent(const char* url);

  /** On start, called once per machine with its current state; then on every change. */
  void onExecution(ExecutionCallback callback) { _onExecution = callback; }
  void onParts(PartsCallback callback) { _onParts = callback; }
  /** The agent is reachable (on start, and again after an outage). */
  void onConnect(ConnectCallback callback) { _onConnect = callback; }
  /** The agent is unreachable. Every machine then gets an execution callback with UNKNOWN. */
  void onDisconnect(DisconnectCallback callback) { _onDisconnect = callback; }

  /** How often to poll, in milliseconds (default 2000). */
  void setInterval(uint32_t ms) { _interval = ms; }
  /** true: ACTIVE only counts as RUNNING when ControllerMode is AUTOMATIC (default false). */
  void setAutomaticOnly(bool automaticOnly) { _automaticOnly = automaticOnly; }

  /** Call from loop(). Polls the agent when it's time; may block up to 10 s if the agent doesn't answer. */
  void loop();

  bool connected() const { return _connected; }

 private:
  std::string _url;
  uint32_t _interval = 2000;
  bool _automaticOnly = false;

  ExecutionCallback _onExecution;
  PartsCallback _onParts;
  ConnectCallback _onConnect;
  DisconnectCallback _onDisconnect;

  std::vector<mtconnect::Machine> _machines;
  std::map<std::string, Execution> _emitted;  // device name -> last reported state
  mtconnect::Header _next;                    // where to continue reading
  bool _haveNext = false;
  bool _connected = false;
  bool _down = false;
  bool _polled = false;
  unsigned long _lastPoll = 0;

  bool poll(std::string& error);
  bool readCurrent(std::string& error);
  bool fetch(const char* request, const std::string& params, std::string& xml, std::string& error);
  void apply(const std::vector<mtconnect::Observation>& observations, bool live);
  void emitState(const mtconnect::Machine& machine);
  mtconnect::Machine* machine(const std::string& name);
};

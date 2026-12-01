#include "IoTFlowsMTConnect.h"

#include <set>

#include "MTConnectHttp.h"

using mtconnect::Header;
using mtconnect::Machine;
using mtconnect::Observation;

static const int SAMPLE_COUNT = 100;  // observations per /sample request, to keep responses small

static std::string urlEncode(const char* text) {
  static const char* HEX_DIGITS = "0123456789ABCDEF";
  std::string out;
  for (const char* p = text; *p; p++) {
    unsigned char c = *p;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      out += c;
    } else {
      out += '%';
      out += HEX_DIGITS[c >> 4];
      out += HEX_DIGITS[c & 15];
    }
  }
  return out;
}

MTConnectAgent::MTConnectAgent(const char* url) : _url(url ? url : "") {
  while (!_url.empty() && _url.back() == '/') _url.pop_back();
}

void MTConnectAgent::loop() {
  if (_polled && millis() - _lastPoll < _interval) return;
  _polled = true;

  std::string error;
  if (poll(error)) {
    if (!_connected) {
      _connected = true;
      _down = false;
      if (_onConnect) _onConnect();
    }
  } else {
    _haveNext = false;
    _connected = false;
    if (!_down && _onDisconnect) _onDisconnect(String(error.c_str()));
    _down = true;
    for (auto& machine : _machines) {
      machine.execution.clear();  // nothing is known while the agent is unreachable
      emitState(machine);
    }
  }
  _lastPoll = millis();
}

/** Read everything new since the last poll. */
bool MTConnectAgent::poll(std::string& error) {
  while (true) {
    if (!_haveNext) return readCurrent(error);

    std::string xml;
    std::string params = "&from=" + std::to_string(_next.nextSequence) + "&count=" + std::to_string(SAMPLE_COUNT);
    if (!fetch("sample", params, xml, error)) return false;
    Header header;
    if (!mtconnect::parseHeader(xml, header) || header.instanceId != _next.instanceId) {
      // Agent restarted, or we fell behind its buffer: start over
      _haveNext = false;
      continue;
    }
    apply(mtconnect::parseObservations(xml), true);
    _next = header;
    if (header.nextSequence > header.lastSequence) return true;  // caught up
  }
}

bool MTConnectAgent::readCurrent(std::string& error) {
  std::string xml;
  if (!fetch("current", "", xml, error)) return false;
  Header header;
  if (!mtconnect::parseHeader(xml, header)) {
    error = "Unexpected response from /current";
    return false;
  }

  std::vector<Observation> observations = mtconnect::parseObservations(xml);
  std::set<std::string> names;
  for (const auto& o : observations) names.insert(o.device);
  for (const auto& name : names) {
    if (Machine* existing = machine(name)) {
      existing->selectDataItems(observations);
      continue;
    }
    Machine added(name, _automaticOnly);
    added.selectDataItems(observations);
    if (added.dataItems.count("Execution")) _machines.push_back(added);  // skips e.g. the "Agent" device
  }
  // Part counts already on the machine are the baseline; after an outage, parts made meanwhile are counted
  apply(observations, false);
  _next = header;
  _haveNext = true;
  return true;
}

void MTConnectAgent::apply(const std::vector<Observation>& observations, bool live) {
  for (const auto& o : observations) {
    Machine* m = machine(o.device);
    if (!m) continue;
    int parts = m->apply(o, live);
    if (parts > 0 && _onParts) _onParts(String(m->name.c_str()), parts, String(m->program().c_str()));
    // Live changes are reported as they happen; a snapshot only once it's fully applied
    if (live) emitState(*m);
  }
  if (!live) {
    for (const auto& m : _machines) emitState(m);
  }
}

void MTConnectAgent::emitState(const Machine& machine) {
  Execution state = machine.state();
  auto last = _emitted.find(machine.name);
  if (last != _emitted.end() && last->second == state) return;
  _emitted[machine.name] = state;
  if (_onExecution) _onExecution(String(machine.name.c_str()), state, String(machine.execution.c_str()));
}

Machine* MTConnectAgent::machine(const std::string& name) {
  for (auto& m : _machines) {
    if (m.name == name) return &m;
  }
  return nullptr;
}

bool MTConnectAgent::fetch(const char* request, const std::string& params, std::string& xml, std::string& error) {
  if (_url.empty()) {
    error = "No agent URL, e.g. MTConnectAgent agent(\"http://192.168.1.50:5000\")";
    return false;
  }
  std::string url = _url + "/" + request + "?path=" + urlEncode(mtconnect::PATH) + params;
  return mtconnect::httpGet(url, xml, error);
}

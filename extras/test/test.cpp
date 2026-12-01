// Offline tests, the same as @iotflows/mtconnect's. Run with ./run.sh
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>

#include "IoTFlowsMTConnect.h"
#include "MTConnectHttp.h"

using namespace mtconnect;

static int failures = 0;

#define CHECK_EQ(actual, expected)                                                                    \
  do {                                                                                                \
    auto a_ = (actual);                                                                               \
    auto e_ = (expected);                                                                             \
    if (!(a_ == e_)) {                                                                                \
      failures++;                                                                                     \
      std::ostringstream s_;                                                                          \
      s_ << a_ << " != " << e_;                                                                       \
      printf("  FAIL %s:%d  %s == %s  (%s)\n", __FILE__, __LINE__, #actual, #expected, s_.str().c_str()); \
    }                                                                                                 \
  } while (0)

static std::string readFile(const char* path) {
  std::ifstream file(path);
  std::stringstream s;
  s << file.rdbuf();
  return s.str();
}

// Real responses captured from https://demo.mtconnect.org
static const std::string CURRENT = readFile("fixtures/current.xml");
static const std::string SAMPLE = readFile("fixtures/sample.xml");

static const char* name(Execution state) {
  static const char* NAMES[] = {"RUNNING", "STOPPED", "UNKNOWN"};
  return NAMES[(int)state];
}

static std::string join(const std::vector<std::string>& lines) {
  std::string out;
  for (const auto& line : lines) out += line + "\n";
  return out;
}

static void parseHeaderTest() {
  Header header;
  CHECK_EQ(parseHeader(SAMPLE, header), true);
  CHECK_EQ(header.instanceId, std::string("1791887049"));
  CHECK_EQ(header.nextSequence, 192660809ull);
  CHECK_EQ(header.lastSequence, 192660808ull);
  CHECK_EQ(parseHeader("<MTConnectError><Header instanceId=\"1\"/><Errors/></MTConnectError>", header), false);
}

static void parseObservationsTest() {
  auto observations = parseObservations(CURRENT);
  std::set<std::string> devices;
  for (const auto& o : observations) devices.insert(o.device);
  CHECK_EQ(join({devices.begin(), devices.end()}), join({"Mazak", "OKUMA"}));
  bool sorted = true;
  for (size_t i = 1; i < observations.size(); i++) sorted &= observations[i - 1].sequence <= observations[i].sequence;
  CHECK_EQ(sorted, true);
  for (const auto& o : observations) {
    if (o.dataItemId != "program_cmt") continue;
    CHECK_EQ(o.value, std::string(""));
    CHECK_EQ(o.subType, std::string("MAIN"));
  }
}

static Machine machineFrom(const std::string& xml, const std::string& device, bool automaticOnly = false) {
  auto observations = parseObservations(xml);
  Machine machine(device, automaticOnly);
  machine.selectDataItems(observations);
  for (const auto& o : observations) {
    if (o.device == device) machine.apply(o, false);
  }
  return machine;
}

static Observation obs(const char* type, const char* dataItemId, const char* value) {
  Observation o;
  o.type = type;
  o.dataItemId = dataItemId;
  o.value = value;
  return o;
}

static void dataItemsTest() {
  Machine mazak = machineFrom(CURRENT, "Mazak");
  CHECK_EQ(mazak.dataItems["Execution"], std::string("execution"));
  CHECK_EQ(mazak.dataItems["ControllerMode"], std::string("mode"));
  CHECK_EQ(mazak.dataItems["PartCount"], std::string("PartCountAct"));
  CHECK_EQ(mazak.dataItems["Program"], std::string("program"));  // MAIN, not ACTIVE
  CHECK_EQ(mazak.dataItems["ProgramComment"], std::string("program_cmt"));
  CHECK_EQ(mazak.dataItems.size(), (size_t)5);
  CHECK_EQ(name(mazak.state()), name(Execution::RUNNING));
  CHECK_EQ(mazak.program(), std::string("101010"));
}

static void partCountTest() {
  Machine okuma = machineFrom(CURRENT, "OKUMA");  // count is 0
  auto count = [&](const char* value) { return okuma.apply(obs("PartCount", "Lppartcount", value), true); };
  CHECK_EQ(count("3"), 3);
  CHECK_EQ(count("3"), 0);
  CHECK_EQ(count("UNAVAILABLE"), 0);
  CHECK_EQ(count("4"), 1);
  CHECK_EQ(count("1"), 1);  // reset to 0, then one more part
  CHECK_EQ(count("0"), 0);
}

static void programCompletedTest() {
  Machine machine("M", false);
  machine.dataItems = {{"Execution", "ex"}};
  auto run = [&](const char* value, bool live = true) { return machine.apply(obs("Execution", "ex", value), live); };
  CHECK_EQ(run("PROGRAM_COMPLETED", false), 0);
  CHECK_EQ(run("ACTIVE"), 0);
  CHECK_EQ(run("PROGRAM_COMPLETED"), 1);
  CHECK_EQ(run("PROGRAM_COMPLETED"), 0);
}

static void stateTest() {
  Machine machine("M", true);
  machine.dataItems = {{"Execution", "ex"}, {"ControllerMode", "mode"}};
  CHECK_EQ(name(machine.state()), name(Execution::UNKNOWN));
  machine.apply(obs("Execution", "ex", "ACTIVE"), true);
  machine.apply(obs("ControllerMode", "mode", "MANUAL"), true);
  CHECK_EQ(name(machine.state()), name(Execution::STOPPED));
  machine.apply(obs("ControllerMode", "mode", "AUTOMATIC"), true);
  CHECK_EQ(name(machine.state()), name(Execution::RUNNING));
  machine.apply(obs("Execution", "ex", "UNAVAILABLE"), true);
  CHECK_EQ(name(machine.state()), name(Execution::UNKNOWN));
}

// A fake agent that serves the captured /current, then the captured /sample, then empty samples
static bool agentUp = true;
static int samples = 0;
static std::vector<std::string> requests;

bool mtconnect::httpGet(const std::string& url, std::string& body, std::string& error) {
  requests.push_back(url);
  if (!agentUp) {
    error = "Can't reach the agent";
    return false;
  }
  if (url.find("/current?") != std::string::npos) {
    body = CURRENT;
  } else if (samples++ == 0) {
    body = SAMPLE;
  } else {
    body = "<MTConnectStreams><Header instanceId=\"1791887049\" nextSequence=\"192660809\" lastSequence=\"192660808\"/>"
           "<Streams/></MTConnectStreams>";
  }
  return true;
}

static void agentTest() {
  std::vector<std::string> events;
  MTConnectAgent agent("http://agent:5000/");
  agent.setInterval(0);
  agent.onExecution([&](const String& device, Execution state, const String& execution) {
    events.push_back(device + " " + name(state) + " " + execution);
  });
  agent.onParts([&](const String& device, int count, const String& program) {
    events.push_back(device + " +" + std::to_string(count) + " " + program);
  });
  agent.onConnect([&] { events.push_back("connect"); });
  agent.onDisconnect([&](const String&) { events.push_back("disconnect"); });

  for (int i = 0; i < 5; i++) agent.loop();
  CHECK_EQ(join(events), join({
                             "Mazak RUNNING ACTIVE",
                             "OKUMA RUNNING ACTIVE",
                             "connect",
                             "OKUMA STOPPED PROGRAM_COMPLETED",  // lasted 0.25 s on the real machine
                             "OKUMA +1 IMTS-2022-1E-MM.MIN",
                             "OKUMA +1 IMTS-2022-4B-MM.MIN",
                             "OKUMA RUNNING ACTIVE",
                         }));
  CHECK_EQ(requests[0].rfind("http://agent:5000/current?path=%2F%2FDataItem%5B%40type%3D%22EXECUTION%22", 0), (size_t)0);
  CHECK_EQ(requests[1].find("&from=192659954&count=100") != std::string::npos, true);

  events.clear();
  agentUp = false;
  agent.loop();
  agent.loop();
  CHECK_EQ(join(events), join({"disconnect", "Mazak UNKNOWN ", "OKUMA UNKNOWN "}));

  events.clear();
  agentUp = true;
  agent.loop();
  CHECK_EQ(join(events), join({"Mazak RUNNING ACTIVE", "OKUMA RUNNING ACTIVE", "connect"}));
}

int main() {
  struct {
    const char* name;
    void (*run)();
  } tests[] = {
      {"parseHeader reads sequences, and fails for an MTConnectError", parseHeaderTest},
      {"parseObservations reads every device, sorted by sequence, including empty elements", parseObservationsTest},
      {"Machine follows the right data items, skipping unwanted subTypes", dataItemsTest},
      {"Machine counts increments and counter resets, and ignores UNAVAILABLE", partCountTest},
      {"Machine without a part counter counts a completed program, only once and only live", programCompletedTest},
      {"Machine state: ACTIVE is RUNNING (only in AUTOMATIC with automaticOnly), UNAVAILABLE is UNKNOWN", stateTest},
      {"MTConnectAgent reports the snapshot, every change in order, UNKNOWN when unreachable, and recovers",
       agentTest},
  };
  for (const auto& test : tests) {
    int before = failures;
    test.run();
    printf("%s %s\n", failures == before ? "ok  " : "FAIL", test.name);
  }
  printf("%s\n", failures ? "FAILED" : "All tests passed");
  return failures ? 1 : 0;
}

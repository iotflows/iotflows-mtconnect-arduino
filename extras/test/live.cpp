// Watches https://demo.mtconnect.org for a while and prints what the library reports.
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "IoTFlowsMTConnect.h"

static const char* STATES[] = {"RUNNING", "STOPPED", "UNKNOWN"};

int main(int argc, char** argv) {
  unsigned long seconds = argc > 1 ? atoi(argv[1]) : 60;
  MTConnectAgent agent("https://demo.mtconnect.org");
  agent.onExecution([](const String& name, Execution state, const String& execution) {
    printf("%6lus %s %s (%s)\n", millis() / 1000, name.c_str(), STATES[(int)state], execution.c_str());
  });
  agent.onParts([](const String& name, int count, const String& program) {
    printf("%6lus %s +%d %s\n", millis() / 1000, name.c_str(), count, program.c_str());
  });
  agent.onConnect([] { printf("%6lus connect\n", millis() / 1000); });
  agent.onDisconnect([](const String& error) { printf("%6lus disconnect: %s\n", millis() / 1000, error.c_str()); });
  setvbuf(stdout, nullptr, _IOLBF, 0);
  while (millis() < seconds * 1000) {
    agent.loop();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
}

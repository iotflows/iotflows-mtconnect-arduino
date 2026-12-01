// Prints each machine's execution state and the parts it makes.
#include <WiFi.h>
#include <IoTFlowsMTConnect.h>

MTConnectAgent agent("https://demo.mtconnect.org");

void setup() {
  Serial.begin(115200);

  WiFi.begin("your-wifi", "your-wifi-password");
  while (WiFi.status() != WL_CONNECTED) delay(500);
  Serial.println("Connected to WiFi.");

  agent.onExecution([](const String& name, Execution state, const String& execution) {
    Serial.printf("%s: %s\n", name.c_str(), execution.c_str());  // OKUMA: ACTIVE
  });
  agent.onParts([](const String& name, int count, const String& program) {
    Serial.printf("%s: +%d part(s) %s\n", name.c_str(), count, program.c_str());  // OKUMA: +1 part(s) IMTS-2022-1E-MM.MIN
  });
  agent.onDisconnect([](const String& error) {
    Serial.printf("Agent unreachable: %s\n", error.c_str());
  });
}

void loop() {
  agent.loop();
}

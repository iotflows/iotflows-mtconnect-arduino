// Publishes each machine's execution state and part counts from an MTConnect agent to IoTFlows.
#include <WiFi.h>
#include <IoTFlowsDevice.h>
#include <IoTFlowsMTConnect.h>

IoTFlowsDevice device("dev_xxxxxxxx", "xxxxxxxx");
MTConnectAgent agent("http://192.168.1.50:5000");

// MTConnect device name -> IoTFlows asset (name, custom identifier or asset_uuid)
IoTFlowsAsset assetFor(const String& mtconnectDevice) {
  if (mtconnectDevice == "OKUMA") return device.asset("Line 10");
  if (mtconnectDevice == "Mazak") return device.asset("Press 4");
  return device.asset(mtconnectDevice.c_str());  // the asset with the same name
}

void setup() {
  Serial.begin(115200);

  // WiFi
  WiFi.begin("your-wifi", "your-wifi-password");
  while (WiFi.status() != WL_CONNECTED) delay(500);
  Serial.println("Connected to WiFi.");

  // Cloud
  if (!device.connect()) {
    Serial.println(device.lastError());
    delay(10000);
    ESP.restart();  // try again
  }
  Serial.println("Connected to IoTFlows.");

  // Execution state: RUNNING, STOPPED or UNKNOWN
  agent.onExecution([](const String& name, Execution state, const String& execution) {
    Serial.printf("%s: %s\n", name.c_str(), execution.isEmpty() ? "agent unreachable" : execution.c_str());
    if (!assetFor(name).execution(state)) Serial.println(device.lastError());
  });

  // Parts made, named after the program
  agent.onParts([](const String& name, int count, const String& program) {
    Serial.printf("%s: +%d part(s) %s\n", name.c_str(), count, program.c_str());
    if (!assetFor(name).count(count, {.partName = program.isEmpty() ? nullptr : program.c_str()})) {
      Serial.println(device.lastError());
    }
  });
}

void loop() {
  agent.loop();
}

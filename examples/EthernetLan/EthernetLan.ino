// Reads the MTConnect agent over Ethernet (machine network) and publishes to IoTFlows over WiFi (internet).
// Ethernet: a W5500 module on SPI. Adjust the pins below to your wiring.
// Select Tools > Partition Scheme > Huge APP: WiFi, Ethernet and TLS together don't fit the default.
#include <WiFi.h>
#include <ETH.h>
#include <SPI.h>
#include <IoTFlowsDevice.h>
#include <IoTFlowsMTConnect.h>

// W5500 pins (ESP32 VSPI defaults; ESP32-S3/C3 boards need others). Use -1 for INT or RST if not connected.
#define ETH_SCK  18
#define ETH_MISO 19
#define ETH_MOSI 23
#define ETH_CS   5
#define ETH_INT  4
#define ETH_RST  14

// The ESP32's address on the machine network: same subnet as the agent, and no gateway,
// so internet traffic always goes over WiFi.
IPAddress ethIp(192, 168, 10, 200);
IPAddress ethSubnet(255, 255, 255, 0);

IoTFlowsDevice device("dev_xxxxxxxx", "xxxxxxxx");
MTConnectAgent agent("http://192.168.10.50:5000");

// MTConnect device name -> IoTFlows asset (name, custom identifier or asset_uuid)
IoTFlowsAsset assetFor(const String& mtconnectDevice) {
  if (mtconnectDevice == "OKUMA") return device.asset("Line 10");
  if (mtconnectDevice == "Mazak") return device.asset("Press 4");
  return device.asset(mtconnectDevice.c_str());  // the asset with the same name
}

void setup() {
  Serial.begin(115200);

  // Ethernet first: its fixed address has no DNS servers, so WiFi's (set when it connects) win
  SPI.begin(ETH_SCK, ETH_MISO, ETH_MOSI);
  if (!ETH.begin(ETH_PHY_W5500, 1, ETH_CS, ETH_INT, ETH_RST, SPI)) Serial.println("Ethernet not found. Check the pins.");
  ETH.config(ethIp, IPAddress(0, 0, 0, 0), ethSubnet);

  // WiFi
  WiFi.begin("your-wifi", "your-wifi-password");
  while (WiFi.status() != WL_CONNECTED) delay(500);
  WiFi.STA.setDefault();  // internet over WiFi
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

  // Agent unreachable: check the Ethernet cable and the agent address
  agent.onDisconnect([](const String& error) {
    Serial.printf("Agent unreachable (Ethernet link %s): %s\n", ETH.linkUp() ? "up" : "down", error.c_str());
  });
}

void loop() {
  agent.loop();
}

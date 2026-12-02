# IoTFlows MTConnect (ESP32)

Watch an MTConnect agent from an ESP32 for each machine's execution state and the parts it makes, and publish them to [IoTFlows](https://iotflows.com) with the [IoTFlows Device](https://github.com/iotflows/iotflows-device-arduino) library.

The Arduino version of [`@iotflows/mtconnect`](https://www.npmjs.com/package/@iotflows/mtconnect). It works the same way.

## Install

Needs the **esp32** board package by Espressif, version 3.0 or newer (Boards Manager). Install this library together with **IoTFlows Device** and **ArduinoJson**.

## Publish to IoTFlows

**File > Examples > IoTFlows MTConnect > IoTFlowsGateway** is a complete gateway:

```cpp
#include <WiFi.h>
#include <IoTFlowsDevice.h>
#include <IoTFlowsMTConnect.h>

IoTFlowsDevice device("dev_xxxxxxxx", "xxxxxxxx");
MTConnectAgent agent("http://192.168.1.50:5000");

void setup() {
  WiFi.begin("your-wifi", "your-wifi-password");
  while (WiFi.status() != WL_CONNECTED) delay(500);
  device.connect();

  agent.onExecution([](const String& name, Execution state, const String& execution) {
    device.asset(name.c_str()).execution(state);
  });
  agent.onParts([](const String& name, int count, const String& program) {
    device.asset(name.c_str()).count(count, {.partName = program.isEmpty() ? nullptr : program.c_str()});
  });
}

void loop() {
  agent.loop();
}
```

This short version assumes each IoTFlows asset has the same name as its MTConnect device. The example also shows how to map names (`OKUMA` → `Line 10`), report errors, and retry if IoTFlows can't be reached at startup. To find the MTConnect device names, open `<agent>/probe` in a browser and look for `<Device name="...">`.

The ESP32 stays connected to IoTFlows. If it loses power or its connection, IoTFlows sets its assets to `UNKNOWN`.

### Machine network without internet

If the agent is on a network without internet access, connect the ESP32 to both: Ethernet to the machine network, WiFi to the internet. **File > Examples > IoTFlows MTConnect > EthernetLan** does this with a W5500 Ethernet module on SPI:

- Set the W5500 pins to your wiring.
- Give the ESP32 a fixed address on the machine network, in the same subnet as the agent. The example sets no gateway on Ethernet, so internet traffic always goes over WiFi.
- Select **Tools > Partition Scheme > Huge APP**. WiFi, Ethernet and TLS together don't fit the default partition.

## Callbacks

| Callback       | Arguments | When |
|----------------|-----------|------|
| `onExecution`  | `name, state, execution` | A machine's state changes. On start, once per machine with its current state. |
| `onParts`      | `name, count, program` | A machine made `count` parts. `program` is "program - comment". |
| `onConnect`    | | The agent is reachable (on start, and again after an outage). |
| `onDisconnect` | `error` | The agent is unreachable. Every machine then gets `onExecution` with `UNKNOWN`. |

`name` is the MTConnect device name. `state` is `Execution::RUNNING`, `STOPPED` or `UNKNOWN`. `execution` is the raw MTConnect value (`ACTIVE`, `READY`, …), or `""` while the agent is unreachable.

Callbacks run inside `agent.loop()`. `loop()` blocks for as long as a request takes, at most 10 s if the agent doesn't answer.

## How it decides

**State**
- `Execution` `ACTIVE` → `RUNNING`.
- `UNAVAILABLE`, or the agent can't be reached → `UNKNOWN`.
- Anything else (`READY`, `INTERRUPTED`, `FEED_HOLD`, …) → `STOPPED`.
- With `setAutomaticOnly(true)`, `ACTIVE` only counts as `RUNNING` when `ControllerMode` is `AUTOMATIC`.

**Parts**
- Every increase of `PartCount` is counted. `TARGET`, `REMAINING`, `BAD`, `ABORTED` and `FAILED` counters are ignored.
- If the counter goes down, it was reset, so its new value is counted as new parts.
- After an outage, parts made in the meantime are counted.
- Machines without a `PartCount` count one part each time `Execution` becomes `PROGRAM_COMPLETED`.

It reads `/current` once, then every change through `/sample`, so brief states between polls (like a 0.25 s `PROGRAM_COMPLETED`) aren't missed. Only the five data items it uses are requested, which keeps responses to a few KB.

## Options

```cpp
agent.setInterval(2000);        // poll every 2 s (default)
agent.setAutomaticOnly(false);  // default
```

Both `http://` and `https://` agents work. Agents on the shop floor are usually plain `http://`, which is also faster for the ESP32.

## Development

`extras/test` runs the library's logic on a computer (macOS or Linux, with a C++17 compiler):

```bash
extras/test/run.sh           # offline tests, with responses captured from demo.mtconnect.org
extras/test/run.sh live 60   # watch https://demo.mtconnect.org for 60 s (needs curl)
```

## License

Apache-2.0

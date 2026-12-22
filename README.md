# IoT Water Quality Monitor

Measures **temperature, turbidity, TDS and pH** of water with an Arduino Uno, and shows the readings on a **16x2 I2C LCD** and a **web dashboard** served by an ESP8266 (NodeMCU). No cloud service or internet connection is needed.

![Web dashboard](docs/images/dashboard.png)

![Hardware setup](docs/images/hardware-setup.webp)

## Features

- Four sensors: temperature (DS18B20), turbidity, TDS, pH
- Temperature compensation for TDS
- Responsive web dashboard that updates every 2 seconds
- Calibration from the web page, stored on the ESP8266
- Built-in hotspot that is always on, so the dashboard works without a router
- WiFi setup page with a list of nearby networks
- 16x2 LCD showing readings and IP address

## How it works

```
 Sensors ──> Arduino Uno ──serial (9600)──> NodeMCU ESP8266 ──> Web dashboard
                                                   └──────────> 16x2 I2C LCD
```

The Uno reads the sensors and sends one text line per cycle. The ESP8266 applies the calibration and displays the result.

```
Temp: 19.0 C | Turbidity: 3.47 V (Porishkar) | TDS: 183 ppm | pH: 7.14 (2.47 V)
```

The status word and pH shown in the Uno's Serial Monitor use the constants in the Uno sketch. The web page and LCD use the calibration saved on the ESP8266.

## Hardware

| Part | Notes |
|---|---|
| Arduino Uno (or CH340 clone) | Reads the sensors |
| NodeMCU ESP8266 | Web server, hotspot, LCD |
| Turbidity sensor with module | Analog output |
| TDS Meter V1.0 with probe | Analog output |
| pH probe with BNC interface board | Board with `Po`, `G`, `V+` pins |
| DS18B20 waterproof probe | Temperature |
| 16x2 LCD with I2C backpack | Address `0x27` or `0x3F` |
| Resistors | 4.7 kΩ, 1 kΩ, 2 kΩ |
| Breadboard, jumper wires, USB cables | |

## Wiring

### Sensors to Arduino Uno

| Sensor | Sensor pin | Uno pin |
|---|---|---|
| Turbidity module | `V` / `G` / `A` | 5V / GND / **A0** |
| TDS board | `+` / `-` / `A` | 5V / GND / **A1** |
| pH board | `V+` / `G` / `Po` | 5V / GND / **A2** |
| DS18B20 | red / black / yellow | 5V / GND / **D4** |

Connect a **4.7 kΩ resistor between D4 and 5V**. Wire colours can differ between suppliers, so check the labels.

### Arduino Uno to NodeMCU

The Uno outputs 5V and the ESP8266 expects 3.3V, so use a voltage divider:

```
Uno D3 ──[ 1kΩ ]──┬── NodeMCU D7
                  │
               [ 2kΩ ]
                  │
Uno GND ──────────┴── NodeMCU G
```

Use `D7`, not `RX`: the NodeMCU's on-board USB chip also drives `RX`.

### LCD to NodeMCU

| LCD | NodeMCU |
|---|---|
| GND | G |
| VCC | VIN (5V from USB) |
| SDA | D2 |
| SCL | D1 |

Many I2C backpacks pull SDA and SCL up to VCC. The ESP8266 pins are rated for 3.3V, so add a level shifter for long-term use.

## Software setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Add the ESP8266 board package (tested with 3.1.2). In *Preferences → Additional boards manager URLs* add:
   `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
3. Install the library **LiquidCrystal I2C** (Frank de Brabander). The other libraries come with the board packages. The DS18B20 code needs no library.
4. Upload [`water_monitor/water_monitor.ino`](water_monitor/water_monitor.ino) with board **Arduino Uno**.
5. Upload [`esp_webserver/esp_webserver.ino`](esp_webserver/esp_webserver.ino) with board **NodeMCU 1.0 (ESP-12E Module)**.

## Usage

1. Power both boards.
2. Connect a phone to the hotspot **`WaterMonitor`** (password `12345678`).
3. Open `http://192.168.4.1`.
4. To join your router, open **WiFi**, choose a network, enter the password and press **Connect**. The page then shows the new IP address. `http://watermonitor.local` may also work, depending on your device.

Change `AP_PASS` in the ESP sketch before real use. The web pages have no login, so anyone on the same network can change calibration and WiFi settings.

## Calibration

Open **Calibration** on the dashboard.

| Sensor | Method |
|---|---|
| Turbidity | Put the probe in clean water, wait for a steady value, press **This is clean water** |
| pH | Keep the probe in a buffer solution for 2–3 minutes, enter its pH and save point 1. Repeat with a second buffer (for example 4.01) for point 2 |
| TDS | Enter the value of a TDS pen meter for the same water |
| Temperature | Enter the value of a thermometer |

**pH board offset (once):** unplug the probe, short the centre of the BNC socket to its outer shell, and turn the offset potentiometer (usually the one next to the BNC) until `Po` reads 2.50 V.

Table salt and tap water are not pH references. Use buffer powder for a real calibration.

## Dashboard ranges

| Reading | Good | Warning | Bad |
|---|---|---|---|
| Turbidity (share of clean-water voltage) | ≥ 90 % (Clear) | 60–90 % (Cloudy) | < 60 % (Dirty) |
| TDS | ≤ 500 ppm | 500–1000 ppm | > 1000 ppm |
| pH | 6.5–8.5 | 6.0–9.0 | outside 6.0–9.0 |

## Troubleshooting

| Problem | Check |
|---|---|
| Dashboard says *No sensor data* | Uno powered, D3 → divider → D7, common ground |
| Temperature shows no data | 4.7 kΩ between D4 and 5V, probe on D4 (not A4) |
| LCD is blank | Contrast screw on the backpack, VCC on VIN, reset the ESP8266 after wiring |
| pH jumps | Keep the TDS probe in a separate glass, check the probe connector |

Keep only the sensing tips of the probes in water. Store the pH probe in its cap solution.

## Project structure

```
water_monitor/     Arduino Uno sketch (sensors)
esp_webserver/     ESP8266 sketch and web pages (pages.h)
docs/images/       Photos used in this README
```

## Limitations

This is an educational prototype. Readings are approximate and have not been verified against laboratory instruments. **Do not decide whether water is safe to drink from these values.**

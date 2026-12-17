# SlopeGuard – Landslide Risk Monitoring and Early Warning System

SlopeGuard is a low-cost prototype that monitors soil moisture, rainfall, and ground tilt using an ESP32. When one or more readings cross the configured thresholds, it activates a buzzer and sends a phone notification through **ntfy** (when Wi-Fi is available).

## Features

- Soil moisture monitoring using an FC-28 sensor
- Rain detection using a raindrop sensor module
- Tilt monitoring using an MPU6050 accelerometer
- Active buzzer warning
- ntfy push notifications over Wi-Fi
- Serial Monitor output for sensor readings and system status

## Hardware

- ESP32 Dev Module (30-pin)
- FC-28 soil moisture sensor
- Raindrop/rain sensor module
- MPU6050 module
- 3-pin active buzzer module
- Breadboard and jumper wires
- USB cable and Wi-Fi connection

## Pin connections

| Module | Module pin | ESP32 |
|---|---|---|
| FC-28 | AO | GPIO 34 |
| FC-28 | VCC / GND | 3V3 / GND |
| Rain sensor | AO | GPIO 35 |
| Rain sensor | VCC / GND | As required by module / GND |
| MPU6050 | SDA | GPIO 21 |
| MPU6050 | SCL | GPIO 22 |
| MPU6050 | VCC / GND | 3V3 / GND |
| Active buzzer | Signal | GPIO 25 |
| Active buzzer | VCC / GND | As required by module / GND |

Connect all module grounds to ESP32 GND. Check your individual module's voltage requirements before powering it. Do not connect a sensor analog output to an ESP32 pin if it can exceed 3.3 V.

## Software requirements

- Arduino IDE
- ESP32 board support package
- Libraries included with the ESP32 Arduino core: `WiFi`, `HTTPClient`, and `Wire`

No separate MPU6050 library is required by this sketch; it reads the MPU6050 over I2C.

## Setup

1. Open `SlopeGuard.ino` in Arduino IDE.
2. Select **ESP32 Dev Module** and the correct serial port.
3. In the sketch, replace `YOUR_WIFI_NAME` and `YOUR_WIFI_PASSWORD`.
4. Install the **ntfy** app on the phone that should receive alerts, or use the ntfy website.
5. Subscribe to the same topic configured in `NTFY_TOPIC` (`landslide-team-7391` by default). Choose your own hard-to-guess topic for a private project.
6. Upload the sketch. Keep the MPU6050 still in its normal position while the board starts so it can measure its baseline angle.
7. Open Serial Monitor at **115200 baud** and observe the readings.
8. Calibrate the thresholds for your particular sensors before demonstrating the project.

## Thresholds to calibrate

The initial values in the code are prototype starting points, not universal values:

- `SOIL_WET_THRESHOLD = 2000`
- `RAIN_WET_THRESHOLD = 2500`
- `TILT_THRESHOLD_DEG = 8.0`

For the FC-28 and rain modules, observe the ADC readings in dry and wet conditions. Adjust the thresholds to suit your modules. The sketch assumes lower ADC readings indicate wetter soil and detected rain; some modules or wiring arrangements may behave differently.

## How it works

1. ESP32 reads soil and rain sensor analog values.
2. MPU6050 measures the tilt angle relative to the startup baseline.
3. The program compares readings with configured thresholds.
4. If a risk condition is detected, the buzzer gives a repeating alert.
5. If Wi-Fi is connected, an ntfy notification is sent. Notifications are rate-limited to avoid repeated messages.

## Important limitations

This is an educational prototype, not a certified landslide prediction or public warning system. Sensor placement, calibration, weather, soil type, installation stability, and network availability affect readings. Do not use it as the sole basis for real-world safety decisions.

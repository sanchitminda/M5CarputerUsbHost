# M5 Cardputer USB Device Detection

An Arduino IDE compatible program for detecting USB devices connected to the M5 Cardputer.

## Features

- **Real-time USB device detection** - Automatically detects when USB devices are connected or disconnected
- **Device information display** - Shows VID, PID, device class, product name, and manufacturer
- **Interactive UI** - Uses the M5 Cardputer's display and keyboard for interaction
- **Detailed view** - Press Fn key to see detailed device information
- **Serial logging** - All device information is also logged to serial for debugging

## Hardware Requirements

- **M5 Cardputer** (ESP32-S3 based)
- USB-C OTG adapter or cable (to connect USB devices)
- USB device to test (keyboard, mouse, flash drive, etc.)

## Software Requirements

### Arduino IDE Setup

1. **Install Arduino IDE** (version 2.0 or later recommended)
   - Download from: https://www.arduino.cc/en/software

2. **Add ESP32 Board Support**
   - Open Arduino IDE
   - Go to `File` → `Preferences`
   - In "Additional Board Manager URLs", add:
     ```
     https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
     ```
   - Go to `Tools` → `Board` → `Boards Manager`
   - Search for "esp32" and install "esp32 by Espressif Systems" (version 2.0.0 or later)

3. **Install M5Cardputer Library**
   - Go to `Tools` → `Manage Libraries`
   - Search for "M5Cardputer"
   - Install "M5Cardputer" by M5Stack

4. **Install M5Unified Library** (dependency)
   - In Library Manager, search for "M5Unified"
   - Install "M5Unified" by M5Stack

## Board Configuration

In Arduino IDE, configure the following settings under `Tools`:

| Setting | Value |
|---------|-------|
| Board | ESP32S3 Dev Module |
| USB Mode | **USB-OTG (TinyUSB)** |
| USB CDC On Boot | **Disabled** |
| Upload Mode | UART0 / Hardware CDC |
| CPU Frequency | 240MHz (WiFi) |
| Flash Mode | QIO 80MHz |
| Flash Size | 8MB (64Mb) |
| Partition Scheme | Default 4MB with spiffs |
| PSRAM | OPI PSRAM |
| Upload Speed | 921600 |
| Port | (Select your M5 Cardputer's port) |

### ⚠️ CRITICAL Settings for USB Host Mode

1. **USB Mode: USB-OTG (TinyUSB)** - Required for USB Host functionality
2. **USB CDC On Boot: Disabled** - **MUST be disabled** or USB Host will fail with `ESP_ERR_INVALID_STATE`

**Note:** With USB CDC disabled, you cannot use Serial Monitor via USB. Debug output will only be shown on the M5 Cardputer's display. If you need serial debugging, use an external USB-to-UART adapter connected to the GPIO pins.

## Installation

1. Clone or download this repository
2. Open `M5Cardputer_USB_Detection.ino` in Arduino IDE
3. Configure board settings as described above
4. Click "Upload" to flash the program to your M5 Cardputer

## Usage

1. Power on your M5 Cardputer with the program installed
2. Connect a USB device via USB-C OTG adapter
3. The device information will be displayed on screen

### Controls

| Key | Action |
|-----|--------|
| R | Refresh the display |
| D | Show detailed device information (when device connected) |

## Display Information

When a USB device is connected, the following information is displayed:

- **Status**: Connection status (CONNECTED/DISCONNECTED)
- **VID:PID**: Vendor ID and Product ID in hexadecimal
- **Class**: USB device class (HID, Mass Storage, Audio, etc.)
- **Speed**: USB speed (Low/Full/High)
- **Product**: Product name string (if available)
- **Mfr**: Manufacturer name string (if available)

### Detailed View (Press D)

- Full VID and PID in hex and decimal
- Device class, subclass, and protocol codes
- USB address and speed
- Serial number (if available)

## USB Device Classes

The program recognizes the following USB device classes:

| Class Code | Description |
|------------|-------------|
| 0x00 | Defined at Interface Level |
| 0x01 | Audio |
| 0x02 | CDC (Communications) |
| 0x03 | HID (Human Interface Device) |
| 0x05 | Physical |
| 0x06 | Image |
| 0x07 | Printer |
| 0x08 | Mass Storage |
| 0x09 | Hub |
| 0x0A | CDC-Data |
| 0x0B | Smart Card |
| 0x0E | Video |
| 0xE0 | Wireless Controller |
| 0xFF | Vendor Specific |

## Troubleshooting

### Device not detected
- Ensure you're using a proper USB-C OTG adapter/cable
- Some devices may require external power (use a powered USB hub)
- Try a different USB device to verify the setup works
- Make sure "USB Mode" is set to "USB-OTG (TinyUSB)" in board settings

### USB Host init failed
- The ESP32-S3's USB port may be in device mode
- Try resetting the M5 Cardputer
- Ensure no other USB drivers are conflicting

### Compilation errors
- Make sure all required libraries are installed
- Verify ESP32 board package version is 2.0.0 or later
- Check that board settings match the configuration above

### VS Code shows include errors
- This is normal - VS Code doesn't have the Arduino/ESP32 libraries
- The code will compile correctly in Arduino IDE with proper libraries installed

### Upload fails
- Try a lower upload speed (460800 or 115200)
- Make sure the correct port is selected
- Hold the boot button while connecting if needed

## Serial Monitor

For debugging, open the Serial Monitor at 115200 baud to see:
- Initialization messages
- Device connection/disconnection events
- Detailed device information

## License

This project is open source and available under the MIT License.

## Acknowledgments

- M5Stack for the M5Cardputer hardware and libraries
- Espressif for the ESP32-S3 and Arduino core
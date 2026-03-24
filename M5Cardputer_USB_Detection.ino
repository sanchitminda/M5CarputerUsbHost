/*
 * M5 Cardputer USB Device Detection
 * 
 * This program detects USB devices connected to the M5 Cardputer
 * and displays their information on the built-in screen.
 * 
 * Hardware: M5 Cardputer (ESP32-S3)
 * 
 * Required Libraries:
 * - M5Cardputer (Install via Arduino Library Manager)
 * 
 * IMPORTANT Board Settings in Arduino IDE:
 * - Board: "ESP32S3 Dev Module"
 * - USB Mode: "USB-OTG (TinyUSB)"
 * - USB CDC On Boot: "Disabled"
 * - Upload Mode: "UART0 / Hardware CDC"
 * 
 * Note: After uploading, you may need to reset the device.
 */

#include <M5Cardputer.h>
#include "usb/usb_host.h"

// Display colors
#define COLOR_BG      TFT_BLACK
#define COLOR_TITLE   TFT_CYAN
#define COLOR_TEXT    TFT_WHITE
#define COLOR_SUCCESS TFT_GREEN
#define COLOR_WARNING TFT_YELLOW
#define COLOR_ERROR   TFT_RED
#define COLOR_INFO    TFT_ORANGE

// Screen dimensions
#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 135

// USB device info
struct USBDeviceInfo {
  bool connected;
  uint16_t vid;
  uint16_t pid;
  String manufacturer;
  String product;
  String serialNum;
  String deviceClass;
  uint8_t classCode;
  uint8_t subclassCode;
  uint8_t protocolCode;
  uint8_t address;
  uint8_t speed;
  uint8_t numConfigs;
};

USBDeviceInfo currentDevice = {false, 0, 0, "", "", "", "", 0, 0, 0, 0, 0, 0};

// USB Host handles
static usb_host_client_handle_t clientHandle = NULL;
static usb_device_handle_t deviceHandle = NULL;
static volatile bool usbHostInstalled = false;
static volatile bool newDeviceConnected = false;
static volatile bool deviceDisconnected = false;
static uint8_t pendingAddress = 0;

// Forward declarations
void displayWelcome();
void displayStatus(const char* status, uint16_t color);
void displayDeviceInfo();
void displayError(const char* error, const char* detail);
void clearDeviceArea();
void drawHeader();
void showDetailedInfo();
String getDeviceClassName(uint8_t classCode);
String getSpeedString(usb_speed_t speed);
void handleDeviceConnection();
void handleDeviceDisconnection();

// USB Host client event callback
static void clientEventCallback(const usb_host_client_event_msg_t *eventMsg, void *arg) {
  switch (eventMsg->event) {
    case USB_HOST_CLIENT_EVENT_NEW_DEV:
      pendingAddress = eventMsg->new_dev.address;
      newDeviceConnected = true;
      break;
    case USB_HOST_CLIENT_EVENT_DEV_GONE:
      deviceDisconnected = true;
      break;
    default:
      break;
  }
}

bool initUSBHostLib() {
  // Install USB Host Library with PHY setup skipped
  // (PHY should be configured by board settings)
  usb_host_config_t hostConfig = {
    .skip_phy_setup = false,
    .intr_flags = ESP_INTR_FLAG_LEVEL1,
  };
  
  esp_err_t err = usb_host_install(&hostConfig);
  if (err == ESP_ERR_INVALID_STATE) {
    // Try with skip_phy_setup = true
    hostConfig.skip_phy_setup = true;
    err = usb_host_install(&hostConfig);
  }
  
  if (err != ESP_OK) {
    return false;
  }
  
  // Register client
  usb_host_client_config_t clientConfig = {
    .is_synchronous = false,
    .max_num_event_msg = 5,
    .async = {
      .client_event_callback = clientEventCallback,
      .callback_arg = NULL,
    },
  };
  
  err = usb_host_client_register(&clientConfig, &clientHandle);
  if (err != ESP_OK) {
    usb_host_uninstall();
    return false;
  }
  
  return true;
}

void setup() {
  // Initialize M5 Cardputer
  auto cfg = M5.config();
  cfg.serial_baudrate = 0;  // Disable serial to free USB
  M5Cardputer.begin(cfg);
  
  // Enable 5V USB power output for connected devices
  M5Cardputer.Power.setUsbOutput(true);
  
  // Setup display
  M5Cardputer.Display.setRotation(1);
  M5Cardputer.Display.fillScreen(COLOR_BG);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextColor(COLOR_TEXT, COLOR_BG);
  
  // Show welcome
  displayWelcome();
  delay(2000);
  
  // Clear and show init status
  M5Cardputer.Display.fillScreen(COLOR_BG);
  drawHeader();
  displayStatus("Initializing USB Host...", COLOR_INFO);
  delay(500);
  
  // Try to initialize USB Host
  if (!initUSBHostLib()) {
    usbHostInstalled = false;
    displayError("USB Host init failed!", "Check board settings:");
    
    M5Cardputer.Display.setTextColor(COLOR_WARNING);
    M5Cardputer.Display.setCursor(5, 75);
    M5Cardputer.Display.println("Tools > USB Mode:");
    M5Cardputer.Display.setCursor(10, 88);
    M5Cardputer.Display.println("USB-OTG (TinyUSB)");
    M5Cardputer.Display.setCursor(5, 103);
    M5Cardputer.Display.println("Tools > USB CDC On Boot:");
    M5Cardputer.Display.setCursor(10, 116);
    M5Cardputer.Display.println("Disabled");
    return;
  }
  
  usbHostInstalled = true;
  displayStatus("Ready! Connect USB device", COLOR_SUCCESS);
}

void loop() {
  M5Cardputer.update();
  
  if (!usbHostInstalled) {
    delay(100);
    return;
  }
  
  // Process USB events
  usb_host_lib_handle_events(0, NULL);
  if (clientHandle) {
    usb_host_client_handle_events(clientHandle, 0);
  }
  
  // Handle device connection
  if (newDeviceConnected) {
    newDeviceConnected = false;
    currentDevice.address = pendingAddress;
    handleDeviceConnection();
  }
  
  // Handle device disconnection
  if (deviceDisconnected) {
    deviceDisconnected = false;
    handleDeviceDisconnection();
  }
  
  // Keyboard handling
  if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
    Keyboard_Class::KeysState state = M5Cardputer.Keyboard.keysState();
    
    for (auto key : state.word) {
      if (key == 'r' || key == 'R') {
        M5Cardputer.Display.fillScreen(COLOR_BG);
        drawHeader();
        if (currentDevice.connected) {
          displayDeviceInfo();
        } else {
          displayStatus("Ready! Connect USB device", COLOR_SUCCESS);
        }
      }
      if ((key == 'd' || key == 'D') && currentDevice.connected) {
        showDetailedInfo();
      }
    }
  }
  
  delay(5);
}

void handleDeviceConnection() {
  displayStatus("Device detected...", COLOR_INFO);
  delay(100);
  
  esp_err_t err = usb_host_device_open(clientHandle, currentDevice.address, &deviceHandle);
  if (err != ESP_OK) {
    displayStatus("Failed to open device", COLOR_ERROR);
    return;
  }
  
  // Get device descriptor
  const usb_device_desc_t *deviceDesc;
  err = usb_host_get_device_descriptor(deviceHandle, &deviceDesc);
  if (err != ESP_OK) {
    usb_host_device_close(clientHandle, deviceHandle);
    deviceHandle = NULL;
    displayStatus("Failed to read device", COLOR_ERROR);
    return;
  }
  
  // Get device info
  usb_device_info_t devInfo;
  memset(&devInfo, 0, sizeof(devInfo));
  err = usb_host_device_info(deviceHandle, &devInfo);
  
  // Fill device info
  currentDevice.connected = true;
  currentDevice.vid = deviceDesc->idVendor;
  currentDevice.pid = deviceDesc->idProduct;
  currentDevice.classCode = deviceDesc->bDeviceClass;
  currentDevice.subclassCode = deviceDesc->bDeviceSubClass;
  currentDevice.protocolCode = deviceDesc->bDeviceProtocol;
  currentDevice.numConfigs = deviceDesc->bNumConfigurations;
  currentDevice.deviceClass = getDeviceClassName(deviceDesc->bDeviceClass);
  
  if (err == ESP_OK) {
    currentDevice.speed = devInfo.speed;
  }
  
  // Get string descriptors
  currentDevice.manufacturer = "";
  currentDevice.product = "";
  currentDevice.serialNum = "";
  
  if (err == ESP_OK) {
    if (devInfo.str_desc_manufacturer) {
      const usb_str_desc_t *str = devInfo.str_desc_manufacturer;
      for (int i = 0; i < (str->bLength - 2) / 2 && i < 30; i++) {
        char c = str->wData[i] & 0xFF;
        if (c >= 32 && c < 127) currentDevice.manufacturer += c;
      }
    }
    
    if (devInfo.str_desc_product) {
      const usb_str_desc_t *str = devInfo.str_desc_product;
      for (int i = 0; i < (str->bLength - 2) / 2 && i < 30; i++) {
        char c = str->wData[i] & 0xFF;
        if (c >= 32 && c < 127) currentDevice.product += c;
      }
    }
    
    if (devInfo.str_desc_serial_num) {
      const usb_str_desc_t *str = devInfo.str_desc_serial_num;
      for (int i = 0; i < (str->bLength - 2) / 2 && i < 30; i++) {
        char c = str->wData[i] & 0xFF;
        if (c >= 32 && c < 127) currentDevice.serialNum += c;
      }
    }
  }
  
  displayDeviceInfo();
}

void handleDeviceDisconnection() {
  if (deviceHandle != NULL) {
    usb_host_device_close(clientHandle, deviceHandle);
    deviceHandle = NULL;
  }
  
  currentDevice.connected = false;
  currentDevice.vid = 0;
  currentDevice.pid = 0;
  currentDevice.manufacturer = "";
  currentDevice.product = "";
  currentDevice.serialNum = "";
  currentDevice.deviceClass = "";
  currentDevice.classCode = 0;
  currentDevice.subclassCode = 0;
  currentDevice.protocolCode = 0;
  currentDevice.address = 0;
  currentDevice.speed = 0;
  currentDevice.numConfigs = 0;
  
  M5Cardputer.Display.fillScreen(COLOR_BG);
  drawHeader();
  displayStatus("Device removed", COLOR_WARNING);
  delay(1000);
  displayStatus("Ready! Connect USB device", COLOR_SUCCESS);
}

void displayWelcome() {
  M5Cardputer.Display.fillScreen(COLOR_BG);
  
  M5Cardputer.Display.setTextColor(COLOR_TITLE);
  M5Cardputer.Display.setTextSize(2);
  M5Cardputer.Display.setCursor(20, 15);
  M5Cardputer.Display.println("M5 Cardputer");
  
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(30, 48);
  M5Cardputer.Display.println("USB Device Detector");
  
  M5Cardputer.Display.setTextColor(COLOR_INFO);
  M5Cardputer.Display.setCursor(90, 68);
  M5Cardputer.Display.println("v1.2");
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, 93);
  M5Cardputer.Display.println("Connect USB device via OTG");
  
  M5Cardputer.Display.setTextColor(COLOR_WARNING);
  M5Cardputer.Display.setCursor(30, 113);
  M5Cardputer.Display.println("R:Refresh  D:Details");
}

void drawHeader() {
  M5Cardputer.Display.fillRect(0, 0, SCREEN_WIDTH, 18, TFT_NAVY);
  M5Cardputer.Display.setTextColor(COLOR_TITLE);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setCursor(50, 5);
  M5Cardputer.Display.println("USB Device Detector");
  M5Cardputer.Display.drawLine(0, 18, SCREEN_WIDTH, 18, COLOR_TITLE);
}

void displayStatus(const char* status, uint16_t color) {
  M5Cardputer.Display.fillRect(0, 45, SCREEN_WIDTH, 50, COLOR_BG);
  M5Cardputer.Display.setTextColor(color);
  M5Cardputer.Display.setTextSize(1);
  int16_t x = (SCREEN_WIDTH - strlen(status) * 6) / 2;
  M5Cardputer.Display.setCursor(x, 65);
  M5Cardputer.Display.println(status);
}

void displayError(const char* error, const char* detail) {
  M5Cardputer.Display.fillRect(0, 20, SCREEN_WIDTH, 40, COLOR_BG);
  M5Cardputer.Display.setTextColor(COLOR_ERROR);
  M5Cardputer.Display.setTextSize(1);
  M5Cardputer.Display.setCursor(5, 25);
  M5Cardputer.Display.println(error);
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, 42);
  M5Cardputer.Display.println(detail);
}

void clearDeviceArea() {
  M5Cardputer.Display.fillRect(0, 20, SCREEN_WIDTH, SCREEN_HEIGHT - 20, COLOR_BG);
}

void displayDeviceInfo() {
  clearDeviceArea();
  
  int y = 22;
  int lh = 12;
  
  M5Cardputer.Display.setTextColor(COLOR_SUCCESS);
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("Status: CONNECTED");
  y += lh;
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("VID:PID: ");
  M5Cardputer.Display.setTextColor(COLOR_INFO);
  M5Cardputer.Display.printf("%04X:%04X", currentDevice.vid, currentDevice.pid);
  y += lh;
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("Class: ");
  M5Cardputer.Display.setTextColor(COLOR_INFO);
  String cls = currentDevice.deviceClass;
  if (cls.length() > 22) cls = cls.substring(0, 19) + "...";
  M5Cardputer.Display.println(cls.length() > 0 ? cls : "Unknown");
  y += lh;
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("Speed: ");
  M5Cardputer.Display.setTextColor(COLOR_INFO);
  M5Cardputer.Display.println(getSpeedString((usb_speed_t)currentDevice.speed));
  y += lh;
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("Product: ");
  M5Cardputer.Display.setTextColor(COLOR_INFO);
  String prod = currentDevice.product;
  if (prod.length() > 20) prod = prod.substring(0, 17) + "...";
  M5Cardputer.Display.println(prod.length() > 0 ? prod : "N/A");
  y += lh;
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("Mfr: ");
  M5Cardputer.Display.setTextColor(COLOR_INFO);
  String mfr = currentDevice.manufacturer;
  if (mfr.length() > 24) mfr = mfr.substring(0, 21) + "...";
  M5Cardputer.Display.println(mfr.length() > 0 ? mfr : "N/A");
  
  M5Cardputer.Display.setTextColor(COLOR_WARNING);
  M5Cardputer.Display.setCursor(30, SCREEN_HEIGHT - 12);
  M5Cardputer.Display.println("R:Refresh  D:Details");
}

void showDetailedInfo() {
  M5Cardputer.Display.fillScreen(COLOR_BG);
  
  M5Cardputer.Display.fillRect(0, 0, SCREEN_WIDTH, 18, TFT_DARKGREEN);
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  M5Cardputer.Display.setCursor(60, 5);
  M5Cardputer.Display.println("Device Details");
  
  int y = 22;
  int lh = 13;
  
  M5Cardputer.Display.setTextColor(COLOR_TEXT);
  
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.printf("VID: 0x%04X (%d)", currentDevice.vid, currentDevice.vid);
  y += lh;
  
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.printf("PID: 0x%04X (%d)", currentDevice.pid, currentDevice.pid);
  y += lh;
  
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.printf("Class: 0x%02X  Sub: 0x%02X", currentDevice.classCode, currentDevice.subclassCode);
  y += lh;
  
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.printf("Protocol: 0x%02X  Cfgs: %d", currentDevice.protocolCode, currentDevice.numConfigs);
  y += lh;
  
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.printf("Addr: %d  %s", currentDevice.address, getSpeedString((usb_speed_t)currentDevice.speed).c_str());
  y += lh;
  
  M5Cardputer.Display.setCursor(5, y);
  M5Cardputer.Display.print("S/N: ");
  String sn = currentDevice.serialNum;
  if (sn.length() > 25) sn = sn.substring(0, 22) + "...";
  M5Cardputer.Display.println(sn.length() > 0 ? sn : "N/A");
  
  M5Cardputer.Display.setTextColor(COLOR_WARNING);
  M5Cardputer.Display.setCursor(55, SCREEN_HEIGHT - 12);
  M5Cardputer.Display.println("Press R to go back");
  
  while (true) {
    M5Cardputer.update();
    
    // Process USB events
    usb_host_lib_handle_events(0, NULL);
    if (clientHandle) {
      usb_host_client_handle_events(clientHandle, 0);
    }
    
    if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) {
      Keyboard_Class::KeysState state = M5Cardputer.Keyboard.keysState();
      for (auto key : state.word) {
        if (key == 'r' || key == 'R') {
          M5Cardputer.Display.fillScreen(COLOR_BG);
          drawHeader();
          if (currentDevice.connected) {
            displayDeviceInfo();
          } else {
            displayStatus("Ready! Connect USB device", COLOR_SUCCESS);
          }
          return;
        }
      }
    }
    
    if (deviceDisconnected) {
      deviceDisconnected = false;
      handleDeviceDisconnection();
      return;
    }
    
    delay(10);
  }
}

String getDeviceClassName(uint8_t classCode) {
  switch (classCode) {
    case 0x00: return "Per Interface";
    case 0x01: return "Audio";
    case 0x02: return "CDC";
    case 0x03: return "HID";
    case 0x05: return "Physical";
    case 0x06: return "Image";
    case 0x07: return "Printer";
    case 0x08: return "Mass Storage";
    case 0x09: return "Hub";
    case 0x0A: return "CDC-Data";
    case 0x0B: return "Smart Card";
    case 0x0D: return "Content Security";
    case 0x0E: return "Video";
    case 0x0F: return "Healthcare";
    case 0x10: return "Audio/Video";
    case 0x11: return "Billboard";
    case 0x12: return "USB-C Bridge";
    case 0xDC: return "Diagnostic";
    case 0xE0: return "Wireless";
    case 0xEF: return "Miscellaneous";
    case 0xFE: return "App Specific";
    case 0xFF: return "Vendor Specific";
    default:   return "Unknown";
  }
}

String getSpeedString(usb_speed_t speed) {
  switch (speed) {
    case USB_SPEED_LOW:  return "Low 1.5M";
    case USB_SPEED_FULL: return "Full 12M";
    case USB_SPEED_HIGH: return "High 480M";
    default: return "Unknown";
  }
}
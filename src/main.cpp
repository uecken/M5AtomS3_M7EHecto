#include "SparkFun_UHF_RFID_Reader.h"
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

//======================================================
// Hardware Serial Definition
//   M5AtomS3 G1→RX pin (Communication with RFID module)
//                G2→TX pin (Communication with RFID module)
//======================================================
#define RX_PIN 1           // G1 - RFID Module
#define TX_PIN 2           // G2 - RFID Module

// RFID module communication serial (UART channel 1)
HardwareSerial rfidSerial(1);

// SparkFun UHF RFIDオブジェクト
RFID rfidModule;

// Specify ThingMagic module type
#define moduleType ThingMagic_M7E_HECTO

// Communication speed
#define RFID_BAUD 38400

// Button related settings
const int BUTTON_PIN = 41;  // M5AtomS3 button pin
volatile bool buttonPressed = false;  // Flag indicating button press state

// Scan related variables
String lastTagId = "";
unsigned long lastTagTime = 0;
const unsigned long DUPLICATE_TIMEOUT = 500; // Duplicate tag resend interval (ms)

// Operation control variables
bool isReaderActive = false;   // RFID reader active state

// Forward declarations
void buttonTask(void* parameter);
bool setupRfidModule(long baudRate);
bool configureMaxRangeScan();

// FreeRTOS task handles
TaskHandle_t rfidTaskHandle = NULL;
TaskHandle_t buttonTaskHandle = NULL;

/**
 * RFID module initialization
 * @param baudRate Communication speed
 * @return true on successful initialization, false on failure
 */
bool setupRfidModule(long baudRate)
{
  Serial.println("Starting RFID module initialization...");
  
  // Stabilization wait time after power on
  delay(500);
  
  // ライブラリに使用シリアルとモジュール種別を設定
  rfidModule.begin(rfidSerial, moduleType);

  // Try initialization with multiple baud rates
  long baudRates[] = {38400, 115200, 9600, baudRate};
  bool moduleResponded = false;
  
  for (int i = 0; i < 4; i++) {
    long testBaud = baudRates[i];
    Serial.printf("Trying baud rate: %ld\n", testBaud);
    
    // Open serial port at specified baud rate
    rfidSerial.begin(testBaud, SERIAL_8N1, RX_PIN, TX_PIN);
    delay(300); // Stabilization wait
    
    // Clear buffer
    while (rfidSerial.available()) {
      rfidSerial.read();
    }
    delay(100);
    
    // Try version retrieval 3 times
    for (int retry = 0; retry < 1; retry++) {
      Serial.printf("Version attempt %d at %ld baud\n", retry + 1, testBaud);
      
      // First try to stop reading (in case module is in continuous read mode)
      rfidModule.stopReading();
      delay(100);
      
      // Clear buffer
      while (rfidSerial.available()) {
        rfidSerial.read();
      }
      
      // Get version
      Serial.println("Sending getVersion command...");
      rfidModule.getVersion();
      delay(200);
      
      Serial.printf("Response code: 0x%02X\n", rfidModule.msg[0]);
      
      if (rfidModule.msg[0] == ALL_GOOD) {
        Serial.printf("Module responded successfully at %ld baud\n", testBaud);
        
        // Display version information
        Serial.printf("Firmware version: %d.%d.%d\n", 
                   rfidModule.msg[1], rfidModule.msg[2], rfidModule.msg[3]);
        
        moduleResponded = true;
        break;
      } else if (rfidModule.msg[0] == ERROR_WRONG_OPCODE_RESPONSE) {
        Serial.println("Module in continuous read mode, trying to stop...");
        rfidModule.stopReading();
        delay(1000);
        
        // Get version again
        rfidModule.getVersion();
        delay(200);
        
        if (rfidModule.msg[0] == ALL_GOOD) {
          Serial.println("Module stopped and responded");
          moduleResponded = true;
          break;
        }
      } else {
        Serial.printf("Unexpected response: 0x%02X\n", rfidModule.msg[0]);
      }
      
      delay(300);
    }
    
    if (moduleResponded) {
      // Set to target baud rate
      if (testBaud != baudRate) {
        Serial.printf("Setting module baud to %ld\n", baudRate);
        rfidModule.setBaud(baudRate);
        delay(200);
        
        // Restart serial at new baud rate
        rfidSerial.begin(baudRate, SERIAL_8N1, RX_PIN, TX_PIN);
        delay(500);
        
        // Verify response at new baud rate
        rfidModule.getVersion();
        delay(200);
        
        if (rfidModule.msg[0] != ALL_GOOD) {
          Serial.println("Failed to switch to target baud rate");
          // Return to original baud rate
          rfidSerial.begin(testBaud, SERIAL_8N1, RX_PIN, TX_PIN);
          delay(300);
        }
      }
      break;
    }
  }
  
  if (!moduleResponded) {
    Serial.println("Module failed to respond at any baud rate");
    Serial.println("Please check:");
    Serial.println("1. Wiring connections");
    Serial.println("2. Power supply (5V, sufficient current)");
    Serial.println("3. Module power LED");
    return false;
  }

  // Apply basic configuration
  Serial.println("Applying basic configuration...");
  
  // Gen2 protocol setting
  rfidModule.setTagProtocol(); 
  delay(100);

  // Antenna port setting (usually 1)
  rfidModule.setAntennaPort();
  delay(100);
  
  // Final verification
  rfidModule.getVersion();
  if (rfidModule.msg[0] != ALL_GOOD) {
    Serial.println("Final verification failed");
    return false;
  }

  Serial.println("RFID module initialized successfully");
  return true;
}

/**
 * RFID reader maximum reading distance configuration
 * @return true on success, false on failure
 */
bool configureMaxRangeScan() {
  Serial.println("Configuring for maximum reading range...");

  // First explicitly stop reading to clear settings
  rfidModule.stopReading();
  delay(100);

  // Gen2 protocol setting
  rfidModule.setTagProtocol(0x05); // GEN2
  
  // Session setting - S1 is suitable for distance priority as tags continue to respond for a long time
  uint8_t sessionCmd[2] = {0x01, 0x01}; // Session S1
  rfidModule.sendMessage(0x93, sessionCmd, 2); // Session setting
  
  // Verify setting result
  if (rfidModule.msg[0] != ALL_GOOD) {
    Serial.println("Failed to set Session S1");
    return false;
  } else {
    Serial.println("Session S1 set successfully");
  }
  
  // Optimize Q value (increase to 5 - reduce collisions with more slots and improve stability)
  uint8_t qValueCmd[2] = {0x03, 0x05};
  rfidModule.sendMessage(0x93, qValueCmd, 2);
  
  // Set search mode to Dual Target (more reliable tag detection)
  uint8_t searchModeCmd[3] = {0x10, 0x01, 0x02}; // 0x02 = Dual Target
  rfidModule.sendMessage(0x9A, searchModeCmd, 3);
  
  // RF modulation/encoding setting (FM0 for maximum distance)
  uint8_t tagEncodingCmd[2] = {0x02, 0x00}; // 0x00 = FM0 (for maximum distance)
  rfidModule.sendMessage(0x93, tagEncodingCmd, 2);
  
  // Set Tari value (pulse width of signal to tag - 25us for maximum distance)
  uint8_t tariCmd[2] = {0x06, 0x01}; // 0x01 = 25us
  rfidModule.sendMessage(0x93, tariCmd, 2);
  
  // Antenna sequence setting (use only antenna 1)
  uint8_t antennaPortCmd[3] = {0x20, 0x01, 0x01}; // 0x01 = antenna port 1
  rfidModule.sendMessage(0x9A, antennaPortCmd, 3);
  
  // Increase dwell time at each frequency (1000ms) - increase tag response opportunities
  // First enable dwell time control
  uint8_t dwellTimeEnableCmd[3] = {0x42, 0x01, 0x00};
  rfidModule.sendMessage(0x9C, dwellTimeEnableCmd, 3);
  
  // Set dwell time to 1000ms (0x03E8)
  uint8_t dwellTimeValueCmd[4] = {0x43, 0xE8, 0x03, 0x00};
  rfidModule.sendMessage(0x9C, dwellTimeValueCmd, 4);
  
  // Set hop time between frequencies longer (more stable reading)
  uint8_t hopTimeCmd[5] = {0x01, 0x64, 0x00, 0x00, 0x00}; // 100ms (0x00000064)
  rfidModule.sendMessage(0x95, hopTimeCmd, 5);
  
  // Link profile setting (for maximum distance)
  uint8_t linkProfileCmd[2] = {0x0A, 0x01}; // 0x01 = high sensitivity profile
  rfidModule.sendMessage(0x93, linkProfileCmd, 2);
  
  // Mirroring parameter setting (reading enhancement by CRC inversion)
  uint8_t mirrorControlCmd[3] = {0x10, 0x00, 0x01};
  rfidModule.sendMessage(0x9B, mirrorControlCmd, 3);
  
  // Perform RF setting (temperature change resistant setting)
  uint8_t tempCompCmd[3] = {0x11, 0x01, 0x01}; // Enable temperature compensation
  rfidModule.sendMessage(0x9B, tempCompCmd, 3);
  
  // Optimize antenna setting (especially return loss)
  uint8_t antennaControlCmd[4] = {0x30, 0x00, 0x01, 0x01}; // Enable auto tuning
  rfidModule.sendMessage(0x9B, antennaControlCmd, 4);
  
  // Minimize thermal limits (maximize operation time)
  uint8_t tempThresholdCmd[3] = {0x05, 0x37, 0x00}; // 55°C (0x37)
  rfidModule.sendMessage(0x97, tempThresholdCmd, 3);
  
  if (rfidModule.msg[0] != ALL_GOOD) {
    Serial.println("Failed to set custom frequency hop table");
    return false;
  }

  rfidModule.disableReadFilter();
  rfidModule.setReadPower(2700); // Maximum output (27dBm)

  // Region setting
  // Take care the frequency satisfies your local certification or not.
  rfidModule.setRegion(0x01); //REGION_NORTHAMERICA 0x01

  // Verify configuration result
  Serial.println("Maximum range configuration completed");
  return (rfidModule.msg[0] == ALL_GOOD);
}

/**
 * RFID tag reading task
 */
void rfidTask(void *parameter) {
  Serial.println("RFID scan task started");
  
  while (true) {
    // Skip if reader is not active
    if (!isReaderActive) {
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    
    // Get current time
    unsigned long currentMillis = millis();
    
    // Check RFID module response
    if (rfidModule.check()) {
      uint8_t responseType = rfidModule.parseResponse();
      
      if (responseType == RESPONSE_IS_TAGFOUND) {
        // Process when tag is found
        int rssi = rfidModule.getTagRSSI();
        byte epcBytes = rfidModule.getTagEPCBytes();
        
        // Build EPC string (no spaces)
        String epcStringNoSpace = "";
        for (byte i = 0; i < epcBytes; i++) {
          if (rfidModule.msg[31 + i] < 0x10) epcStringNoSpace += "0";
          epcStringNoSpace += String(rfidModule.msg[31 + i], HEX);
        }
        
        // Time check - prevent reading the same tag continuously
        if (lastTagId != epcStringNoSpace || currentMillis - lastTagTime > DUPLICATE_TIMEOUT) {
          // If tag is different from previous or certain time has passed
          lastTagId = epcStringNoSpace;
          lastTagTime = currentMillis;
          
          // Output in requested format: EPC,RSSI
          Serial.print(epcStringNoSpace);
          Serial.print(",");
          Serial.println(rssi);
        }
      }
    }
    
    // Short delay for task switching
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

/**
 * Button processing task
 */
void buttonTask(void *parameter) {
  bool prevButtonState = false;  // Previous button state
  
  Serial.println("Button monitoring task started");

  // Button pin setting
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  
  while (true) {
    // Get button state
    bool currentButtonState = !digitalRead(BUTTON_PIN); // Invert due to pull-up
    
    // Detect button state change
    if (currentButtonState != prevButtonState) {
      if (currentButtonState) {
        // Moment button is pressed
        Serial.println("Button pressed - Starting RFID scan...");
        isReaderActive = true;
        rfidModule.startReading();
      } else {
        // Moment button is released
        Serial.println("Button released - Stopping RFID scan...");
        isReaderActive = false;
        rfidModule.stopReading();
      }
      
      prevButtonState = currentButtonState;
    }
        
    // Short delay for task switching
    vTaskDelay(pdMS_TO_TICKS(30));
  }
}

/**
 * setup(): Initialization process
 */
void setup()
{
  // Initialize serial debug (USB serial)
  Serial.begin(115200);
  delay(100);  // Wait for USB serial to stabilize
  
  // GPIO configuration and initialization
  Serial.println("Configuring GPIO pins...");
  
  // RFID serial pin configuration
  pinMode(RX_PIN, INPUT);
  pinMode(TX_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  
  Serial.println("GPIO configuration completed");
  
  // Initialization message
  Serial.println("===============================================");
  Serial.println("M5AtomS3 with M7E RFID Reader - Simple Mode");
  Serial.println("Press button to scan RFID tags");
  Serial.println("Output format: EPC,RSSI");
  Serial.println("===============================================");
  
  // Output hardware diagnostic information
  Serial.printf("ESP32 Chip: %s\n", ESP.getChipModel());
  Serial.printf("CPU Frequency: %d MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
  Serial.printf("RFID Serial pins - RX: %d, TX: %d\n", RX_PIN, TX_PIN);
  
  // Additional wait time for power stabilization
  Serial.println("Waiting for hardware stabilization...");
  delay(1000);
  
  // RFID module initialization
  Serial.println("Starting RFID module initialization...");
  if (!setupRfidModule(RFID_BAUD))
  {
    Serial.println("RFID module failed to respond. Please check:");
    Serial.println("1. Power supply: 5V, >500mA capacity");
    Serial.println("2. Wiring: RX->G1, TX->G2 on M5AtomS3");
    Serial.println("3. M7E module power LED should be ON");
    Serial.println("4. Try different baud rates if module was configured differently");
    
    // Continue system even on error (USB communication is possible)
    Serial.println("Continuing with USB interface only...");
  } else {
    Serial.println("RFID module initialized successfully!");
    
    // Apply maximum communication distance scan settings
    Serial.println("Configuring for maximum reading range...");
    if (configureMaxRangeScan()) {
      Serial.println("Maximum range scan mode configured successfully");
    } else {
      Serial.println("Warning: Maximum range configuration may be incomplete");
    }
  }

  // Create tasks
  xTaskCreatePinnedToCore(rfidTask, "RFID Task", 8192, NULL, 1, &rfidTaskHandle, 1);
  xTaskCreatePinnedToCore(buttonTask, "Button Task", 2048, NULL, 2, &buttonTaskHandle, 1);

  Serial.println("Setup complete - system running");
  Serial.println("Press button to start scanning RFID tags");
}

/**
 * loop(): Main loop (essentially does nothing since using FreeRTOS tasks)
 */
void loop()
{
  vTaskDelay(10000);
}

 
//fire-detection-fyp-jana - UART LoRa Version - ALL SENSORS
#include <DHT.h>
#include <MQUnifiedsensor.h>
#include <HardwareSerial.h>

/*********************** LoRa UART Definitions ***********************/
#define LORA_RX 16  // Connect to LoRa TX
#define LORA_TX 17  // Connect to LoRa RX
#define LORA_BAUD 9600

HardwareSerial LoRaSerial(2);  // Using UART2

/*********************** Sensors Setups ***********************/
//DHT Sensor Setup
#define dhtPin 32
#define dhtTYPE DHT11
DHT dht(dhtPin, dhtTYPE);

//MQ-2 Smoke Sensor Setup
#define smokePin 33
#define board "ESP32"
#define type "MQ-2"
#define voltageResolution 3.3
#define adcBitResolution 12
#define RatioMQ2CleanAir 9.8

MQUnifiedsensor MQ2(board, voltageResolution, adcBitResolution, smokePin, type);

//Flame Sensor Setup
#define flamePin 34

//Light Sensor Setup
#define lightPin 35  // Analog pin for light sensor (LDR)

//Soil Humidity Sensor Setup
#define soilPin 27  // Analog pin for capacitive soil moisture sensor

/*********************** Thresholds ***********************/
#define TEMP_THRESHOLD 50.0
#define SMOKE_THRESHOLD 2000  // Default, will be overridden by calibration
#define SMOKE_SENSITIVITY 500  // How much above baseline triggers alert
#define FLAME_THRESHOLD 1500  // Default, will be overridden by calibration
#define FLAME_SENSITIVITY 300  // How much below baseline triggers alert

// Light sensor thresholds
#define LIGHT_BURST_SENSITIVITY 800   // Sudden bright flash (fire burst)
#define LIGHT_DIM_SENSITIVITY 800     // Sudden dimming (smoke obscuring light)
#define LIGHT_CONSECUTIVE_READS 3     // Need 3 consecutive abnormal readings
#define RECALIBRATION_INTERVAL 3600000  // Recalibrate every hour (in milliseconds)

// Soil humidity thresholds
#define SOIL_DRY_THRESHOLD 30  // Below 30% = very dry (fire risk)
#define SOIL_CHECK_INTERVAL 10000  // Check every 10 seconds

#define ACK_TIMEOUT 10000
#define MAX_RETRIES 10

// Global variables for dynamic thresholds
float g_flameThreshold = FLAME_THRESHOLD;
float g_smokeThreshold = SMOKE_THRESHOLD;
float g_lightBaseline = 0;  // Single adaptive baseline
unsigned long g_lastRecalibrationTime = 0;

/*********************** Alert Types ***********************/
enum AlertType {
  NO_ALERT = 0,
  TEMP_ALERT = 1,
  SMOKE_ALERT = 2,
  FLAME_ALERT = 3,
  LIGHT_BURST_ALERT = 4,  // Sudden bright flash
  LIGHT_DIM_ALERT = 5,    // Sudden dimming (smoke)
  SOIL_DRY_ALERT = 6      // Very dry soil (fire risk)
};

/*********************** Synchronization Objects ***********************/
SemaphoreHandle_t xAlertSemaphore;
SemaphoreHandle_t xDataMutex;
QueueHandle_t xAlertQueue;

// Task handles for suspension/resumption
TaskHandle_t xDhtTaskHandle = NULL;
TaskHandle_t xSmokeTaskHandle = NULL;
TaskHandle_t xFlameTaskHandle = NULL;
TaskHandle_t xLightTaskHandle = NULL;
TaskHandle_t xSoilTaskHandle = NULL;

/*********************** Shared Data (Protected by Mutex) ***********************/
struct SensorData {
  float temperature;
  float humidity;
  float heatIndex;
  float smokePPM;
  float flameValue;
  float lightValue;
  float soilHumidity;
  bool alertActive;
};

SensorData sensorData = {0, 0, 0, 0, 0, 0, 0, false};

/*********************** LoRa Helper Functions ***********************/
void loraSend(String message) {
  LoRaSerial.println(message);
  Serial.println("[LoRa TX] " + message);
}

String loraReceive(unsigned long timeout) {
  String incoming = "";
  unsigned long startTime = millis();
  unsigned long lastByteTime = 0;
  
  while (millis() - startTime < timeout) {
    if (LoRaSerial.available()) {
      char c = LoRaSerial.read();
      lastByteTime = millis();
      
      if (c == '\n' || c == '\r') {
        if (incoming.length() > 0) {
          Serial.println("[LoRa RX] " + incoming);
          return incoming;
        }
      } else if (c >= 32 && c <= 126) {
        incoming += c;
      }
    } else if (incoming.length() > 0 && (millis() - lastByteTime > 100)) {
      Serial.println("[LoRa RX] " + incoming);
      return incoming;
    }
    delay(2);
  }
  
  if (incoming.length() > 0) {
    Serial.println("[LoRa RX] " + incoming + " (timeout)");
    return incoming;
  }
  
  return "";
}

/*********************** Task Prototypes ***********************/
void dhtSensor(void * parameter);
void smokeSensor(void * parameter);
void flameSensor(void * parameter);
void lightSensor(void * parameter);
void soilSensor(void * parameter);


void alertHandler(void * parameter);

/************************void Setup************************/
void setup() {
  Serial.begin(9600);
  delay(500);
  
  Serial.println("\n=== Fire Detection System Starting (ALL SENSORS) ===");

  //DHT Sensor Initialization
  dht.begin();
  Serial.println("DHT11 initialized");

  //MQ-2 Sensor Initialization
  MQ2.setRegressionMethod(1);
  MQ2.setA(521853);
  MQ2.setB(-3.821);
  MQ2.init();

  Serial.print("Initial MQ-2 setup");
  float calcR0 = 0;

  for(int i = 1; i <= 10; i++) {
    MQ2.update();
    calcR0 += MQ2.calibrate(RatioMQ2CleanAir);
    Serial.print(".");
  }

  MQ2.setR0(calcR0 / 10);
  Serial.println(" done!");

  if(isinf(calcR0)) { 
    Serial.println("ERROR: R0 infinite — check wiring"); 
    while(1);
  }
  if(calcR0 == 0) { 
    Serial.println("ERROR: R0 is zero — check wiring"); 
    while(1);
  }

  //LoRa UART Setup
  Serial.println("Initializing LoRa UART...");
  LoRaSerial.begin(LORA_BAUD, SERIAL_8N1, LORA_RX, LORA_TX);
  
  delay(1000);
  
  while(LoRaSerial.available()) {
    LoRaSerial.read();
  }
  
  Serial.println("LoRa UART initialized successfully");

  //Flame Sensor Calibration
  Serial.print("Calibrating flame sensor (reading baseline)");
  float flameBaseline = 0;
  for(int i = 0; i < 20; i++) {
    flameBaseline += analogRead(flamePin);
    Serial.print(".");
    delay(100);
  }
  flameBaseline = flameBaseline / 20;
  Serial.println(" done!");
  Serial.printf("Flame sensor baseline: %.2f\n", flameBaseline);
  
  g_flameThreshold = flameBaseline - FLAME_SENSITIVITY;
  Serial.printf("Flame threshold will be: %.2f (baseline - %d)\n", g_flameThreshold, FLAME_SENSITIVITY);

  // Wait 3 minutes for smoke sensor warm-up
  Serial.println("\n=== SMOKE SENSOR WARM-UP ===");
  Serial.println("Waiting 3 minutes for MQ-2 sensor to heat up...");
  Serial.println("This is necessary for accurate baseline calibration.");
  
  for(int min = 1; min <= 3; min++) {
    Serial.printf("Warm-up progress: %d/3 minutes\n", min);
    delay(60000);
  }
  
  Serial.println("Warm-up complete! Calibrating smoke sensor...");
  
  // Smoke Sensor Calibration
  float smokeBaseline = 0;
  for(int i = 0; i < 20; i++) {
    MQ2.update();
    smokeBaseline += MQ2.readSensor();
    Serial.print(".");
    delay(100);
  }
  smokeBaseline = smokeBaseline / 20;
  Serial.println(" done!");
  Serial.printf("Smoke sensor baseline: %.2f PPM\n", smokeBaseline);
  
  g_smokeThreshold = smokeBaseline + SMOKE_SENSITIVITY;
  Serial.printf("Smoke threshold will be: %.2f (baseline + %d)\n", g_smokeThreshold, SMOKE_SENSITIVITY);
  
  // Light Sensor Calibration
  Serial.println("\nCalibrating light sensor...");
  Serial.print("Establishing baseline for current conditions");
  
  float lightBaseline = 0;
  for(int i = 0; i < 20; i++) {
    lightBaseline += analogRead(lightPin);
    Serial.print(".");
    delay(100);
  }
  g_lightBaseline = lightBaseline / 20;
  g_lastRecalibrationTime = millis();
  
  Serial.println(" done!");
  Serial.printf("Light baseline: %.2f\n", g_lightBaseline);
  Serial.printf("Burst threshold: %.2f (baseline + %d)\n", g_lightBaseline + LIGHT_BURST_SENSITIVITY, LIGHT_BURST_SENSITIVITY);
  Serial.printf("Dim threshold: %.2f (baseline - %d)\n", g_lightBaseline - LIGHT_DIM_SENSITIVITY, LIGHT_DIM_SENSITIVITY);
  Serial.println("Note: Light sensor will auto-recalibrate every hour");
  
  // Soil Humidity Sensor Calibration
  Serial.println("\nCalibrating soil humidity sensor...");
  Serial.print("Reading initial soil moisture");
  float soilValue = analogRead(soilPin);
  Serial.println(" done!");
  Serial.printf("Current soil moisture reading: %.2f\n", soilValue);
  Serial.printf("Dry threshold: %d%% (alert when below)\n", SOIL_DRY_THRESHOLD);
  
  Serial.println("\nAll sensors calibrated and ready!\n");

  //Create Synchronization Objects
  xAlertSemaphore = xSemaphoreCreateBinary();
  xDataMutex = xSemaphoreCreateMutex();
  xAlertQueue = xQueueCreate(10, sizeof(AlertType));

  if(xAlertSemaphore == NULL || xDataMutex == NULL || xAlertQueue == NULL) {
    Serial.println("ERROR: Failed to create synchronization objects!");
    while(1);
  }

  //Create Tasks
  xTaskCreatePinnedToCore(
    dhtSensor,
    "DHT Sensor",
    4096,
    NULL,
    2,
    &xDhtTaskHandle,
    0);

  xTaskCreatePinnedToCore(
    smokeSensor,
    "Smoke Sensor",
    4096,
    NULL,
    2,
    &xSmokeTaskHandle,
    0);

  xTaskCreatePinnedToCore(
    flameSensor,
    "Flame Sensor",
    4096,
    NULL,
    2,
    &xFlameTaskHandle,
    0);

  xTaskCreatePinnedToCore(
    lightSensor,
    "Light Sensor",
    4096,
    NULL,
    2,
    &xLightTaskHandle,
    0);

  xTaskCreatePinnedToCore(
    soilSensor,
    "Soil Sensor",
    4096,
    NULL,
    2,
    &xSoilTaskHandle,
    0);

  xTaskCreatePinnedToCore(
    alertHandler,
    "Alert Handler",
    8192,
    NULL,
    3,
    NULL,
    1);

  Serial.println("=== All systems ready ===\n");
} 

void loop() {
  // Empty - all work done in tasks
}

/*********************** Task Definitions ***********************/
void dhtSensor(void * parameter) {
  Serial.println("[DHT] Task started");
  
  while(true) {
    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if(!isnan(h) && !isnan(t)) {
      float heatIndex = dht.computeHeatIndex(t, h, false);
      
      if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
        sensorData.temperature = t;
        sensorData.humidity = h;
        sensorData.heatIndex = heatIndex;
        
        if(!sensorData.alertActive && heatIndex > TEMP_THRESHOLD) {
          Serial.printf("[DHT] High temperature detected: %.2f°C (Heat Index: %.2f)\n", t, heatIndex);
          AlertType alert = TEMP_ALERT;
          xQueueSend(xAlertQueue, &alert, 0);
        }
        
        xSemaphoreGive(xDataMutex);
      }
    } else {
      Serial.println("[DHT] Failed to read sensor!");
    }

    vTaskDelay(2000 / portTICK_PERIOD_MS);
  }
}

void smokeSensor(void * parameter) {
  Serial.println("[SMOKE] Task started");
  
  while(true) {
    MQ2.update();
    float smokePPM = MQ2.readSensor();
    
    if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
      sensorData.smokePPM = smokePPM;
      
      if(!sensorData.alertActive && smokePPM > g_smokeThreshold) {
        Serial.printf("[SMOKE] Smoke detected: %.2f PPM (threshold: %.2f)\n", smokePPM, g_smokeThreshold);
        AlertType alert = SMOKE_ALERT;
        xQueueSend(xAlertQueue, &alert, 0);
      }
      
      xSemaphoreGive(xDataMutex);
    }

    vTaskDelay(500 / portTICK_PERIOD_MS);
  }
}

void flameSensor(void * parameter) {
  Serial.println("[FLAME] Task started");
  
  while(true) {
    float flameValue = analogRead(flamePin);
    
    if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
      sensorData.flameValue = flameValue;
      
      if(!sensorData.alertActive && flameValue < g_flameThreshold) {
        Serial.printf("[FLAME] Flame detected: %.2f (threshold: %.2f)\n", flameValue, g_flameThreshold);
        AlertType alert = FLAME_ALERT;
        xQueueSend(xAlertQueue, &alert, 0);
      }
      
      xSemaphoreGive(xDataMutex);
    }

    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
}

void lightSensor(void * parameter) {
  Serial.println("[LIGHT] Task started");
  
  int consecutiveBurstCount = 0;
  int consecutiveDimCount = 0;
  
  while(true) {
    float lightValue = analogRead(lightPin);
    
    // Auto-recalibrate every hour
    if(millis() - g_lastRecalibrationTime > RECALIBRATION_INTERVAL) {
      Serial.println("[LIGHT] Auto-recalibrating baseline (1 hour elapsed)...");
      
      if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
        if(!sensorData.alertActive) {
          float newBaseline = 0;
          for(int i = 0; i < 20; i++) {
            newBaseline += analogRead(lightPin);
            delay(50);
          }
          g_lightBaseline = newBaseline / 20;
          g_lastRecalibrationTime = millis();
          
          Serial.printf("[LIGHT] New baseline: %.2f\n", g_lightBaseline);
        }
        xSemaphoreGive(xDataMutex);
      }
    }
    
    if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
      sensorData.lightValue = lightValue;
      
      if(!sensorData.alertActive) {
        float burstThreshold = g_lightBaseline + LIGHT_BURST_SENSITIVITY;
        float dimThreshold = g_lightBaseline - LIGHT_DIM_SENSITIVITY;
        
        if(lightValue > burstThreshold) {
          consecutiveBurstCount++;
          consecutiveDimCount = 0;
          
          if(consecutiveBurstCount >= LIGHT_CONSECUTIVE_READS) {
            Serial.printf("[LIGHT] Burst detected! Value: %.2f, Threshold: %.2f\n", lightValue, burstThreshold);
            AlertType alert = LIGHT_BURST_ALERT;
            xQueueSend(xAlertQueue, &alert, 0);
            consecutiveBurstCount = 0;
          }
        } else if(lightValue < dimThreshold) {
          consecutiveDimCount++;
          consecutiveBurstCount = 0;
          
          if(consecutiveDimCount >= LIGHT_CONSECUTIVE_READS) {
            Serial.printf("[LIGHT] Dimming detected! Value: %.2f, Threshold: %.2f\n", lightValue, dimThreshold);
            AlertType alert = LIGHT_DIM_ALERT;
            xQueueSend(xAlertQueue, &alert, 0);
            consecutiveDimCount = 0;
          }
        } else {
          consecutiveBurstCount = 0;
          consecutiveDimCount = 0;
        }
      }
      
      xSemaphoreGive(xDataMutex);
    }

    vTaskDelay(200 / portTICK_PERIOD_MS);
  }
}

void soilSensor(void * parameter) {
  Serial.println("[SOIL] Task started");
  
  while(true) {
    // Read analog value from capacitive soil sensor
    int soilRaw = analogRead(soilPin);
    
    // Convert to percentage (adjust these values based on your sensor calibration)
    // Typical: Air (dry) = ~3000, Water = ~1300
    float soilHumidity = map(soilRaw, 3000, 1300, 0, 100);
    soilHumidity = constrain(soilHumidity, 0, 100);
    
    if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
      sensorData.soilHumidity = soilHumidity;
      
      if(!sensorData.alertActive && soilHumidity < SOIL_DRY_THRESHOLD) {
        Serial.printf("[SOIL] Very dry soil detected: %.1f%% (threshold: %d%%)\n", soilHumidity, SOIL_DRY_THRESHOLD);
        Serial.println("[SOIL] Increased fire risk due to dry conditions!");
        AlertType alert = SOIL_DRY_ALERT;
        xQueueSend(xAlertQueue, &alert, 0);
      }
      
      xSemaphoreGive(xDataMutex);
    }

    vTaskDelay(SOIL_CHECK_INTERVAL / portTICK_PERIOD_MS);
  }
}

void alertHandler(void * parameter) {
  Serial.println("[ALERT] Handler started");
  AlertType alertType;
  
  while(true) {
    if(xQueueReceive(xAlertQueue, &alertType, portMAX_DELAY) == pdTRUE) {
      
      Serial.println("[ALERT] Suspending all sensor tasks...");
      vTaskSuspend(xDhtTaskHandle);
      vTaskSuspend(xSmokeTaskHandle);
      vTaskSuspend(xFlameTaskHandle);
      vTaskSuspend(xLightTaskHandle);
      vTaskSuspend(xSoilTaskHandle);
      
      if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
        sensorData.alertActive = true;
        xSemaphoreGive(xDataMutex);
      }
      
      String alertMessage = "ALERT:";
      switch(alertType) {
        case TEMP_ALERT:
          alertMessage += "TEMP:" + String(sensorData.heatIndex, 1);
          break;
        case SMOKE_ALERT:
          alertMessage += "SMOKE:" + String(sensorData.smokePPM, 0);
          break;
        case FLAME_ALERT:
          alertMessage += "FLAME:" + String(sensorData.flameValue, 0);
          break;
        case LIGHT_BURST_ALERT:
          alertMessage += "LIGHT_BURST:" + String(sensorData.lightValue, 0);
          break;
        case LIGHT_DIM_ALERT:
          alertMessage += "LIGHT_DIM:" + String(sensorData.lightValue, 0);
          break;
        case SOIL_DRY_ALERT:
          alertMessage += "SOIL_DRY:" + String(sensorData.soilHumidity, 1);
          break;
        default:
          alertMessage += "UNKNOWN";
      }
      
      Serial.println("\n========================================");
      Serial.println("[ALERT] FIRE DETECTED!");
      Serial.println("Message: " + alertMessage);
      Serial.println("Waiting for acknowledgment...");
      Serial.println("========================================");
      
      // STAGE 1: Wait for ACK
      bool ackReceived = false;
      int retries = 0;
      
      while (!ackReceived && retries < MAX_RETRIES) {
        loraSend(alertMessage);
        Serial.printf("[ALERT] Sent (attempt %d/%d)\n", retries + 1, MAX_RETRIES);
        
        vTaskDelay(500 / portTICK_PERIOD_MS);
        
        String incoming = loraReceive(ACK_TIMEOUT);
        
        if (incoming == "ACK") {
          Serial.println("[ALERT] ✓ ACK received! Message delivered successfully.");
          ackReceived = true;
        } else if (incoming.length() > 0) {
          Serial.println("[ALERT] Unexpected response: " + incoming);
        }
        
        if (!ackReceived) {
          retries++;
          if(retries < MAX_RETRIES) {
            Serial.println("[ALERT] No ACK received, retrying...");
            vTaskDelay(3000 / portTICK_PERIOD_MS);
          }
        }
      }
      
      if(!ackReceived) {
        Serial.println("[ALERT] ✗ WARNING: Max retries reached, no ACK received!");
        Serial.println("[ALERT] Cannot confirm message delivery. System halted.");
        continue;
      }
      
      // STAGE 2: Wait for decision
      Serial.println("[ALERT] Waiting for image processing decision...");
      Serial.println("[ALERT] Expecting: CONTINUE (false alarm) or FIRE_CONFIRMED (real fire)");
      
      bool decisionReceived = false;
      
      while (!decisionReceived) {
        String incoming = loraReceive(100);
        
        if (incoming.length() > 0) {
          Serial.println("[ALERT] Decision received: " + incoming);
          
          if (incoming == "CONTINUE") {
            Serial.println("[ALERT] ✓ FALSE ALARM - Resuming normal monitoring\n");
            decisionReceived = true;
            
            if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
              sensorData.alertActive = false;
              xSemaphoreGive(xDataMutex);
            }
            
            xQueueReset(xAlertQueue);
            
            Serial.println("[ALERT] Resuming all sensor tasks...\n");
            vTaskResume(xDhtTaskHandle);
            vTaskResume(xSmokeTaskHandle);
            vTaskResume(xFlameTaskHandle);
            vTaskResume(xLightTaskHandle);
            vTaskResume(xSoilTaskHandle);
            
            vTaskDelay(3000 / portTICK_PERIOD_MS);
            
          } else if (incoming == "FIRE_CONFIRMED") {
            Serial.println("[ALERT] ✗ FIRE CONFIRMED - Firefighters dispatched!");
            Serial.println("[ALERT] System remains suspended. Waiting for SAFE command.");
            decisionReceived = true;
            
            bool safeReceived = false;
            while (!safeReceived) {
              String safeMsg = loraReceive(100);
              
              if (safeMsg == "SAFE") {
                Serial.println("[ALERT] ✓ SAFE command received - Resuming monitoring\n");
                safeReceived = true;
                
                if(xSemaphoreTake(xDataMutex, portMAX_DELAY) == pdTRUE) {
                  sensorData.alertActive = false;
                  xSemaphoreGive(xDataMutex);
                }
                
                xQueueReset(xAlertQueue);
                
                vTaskResume(xDhtTaskHandle);
                vTaskResume(xSmokeTaskHandle);
                vTaskResume(xFlameTaskHandle);
                vTaskResume(xLightTaskHandle);
                vTaskResume(xSoilTaskHandle);
                
                vTaskDelay(3000 / portTICK_PERIOD_MS);
              }
            }
          }
        }
        
        vTaskDelay(100 / portTICK_PERIOD_MS);
      }
    }
  }
}
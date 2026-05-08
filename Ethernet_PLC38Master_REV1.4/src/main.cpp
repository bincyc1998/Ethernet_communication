// modified ethernet code for 4 slave input and 4 master output control,
// if disconnection is detected output Q1_2 is set HIGH.

#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xFA, 0xD4 };
IPAddress ip(172, 24, 102, 156);
IPAddress slaveIP(172, 24, 102, 157);

const uint16_t PORT = 5000;

EthernetClient client;
SemaphoreHandle_t dataMutex;

struct IOData {
  bool d0,d1,d2,d3,d4,d6,d7,d8;
  bool d13,d14,d15,d16,d17,d18;
  int a9,a10,a11,a12;
};

IOData data;

void applySlaveInputs(String msg) {

  if (!msg.startsWith("S:")) return;

  int v[4] = {0};
  int idx = 0, start = 2;

  for (int i = 2; i <= msg.length() && idx < 4; i++) {
    if (i == msg.length() || msg[i] == ',') {
      v[idx++] = msg.substring(start, i).toInt();
      start = i + 1;
    }
  }

  if (idx == 4) {
    digitalWrite(R1_1, v[0]);
    digitalWrite(R1_2, v[1]);
    digitalWrite(R1_3, v[2]);
    digitalWrite(R1_4, v[3]);

    Serial.print("[OUT] ");
    Serial.println(msg);
  }
}

void resetOutputs() {
  digitalWrite(R1_1, LOW);
  digitalWrite(R1_2, LOW);
  digitalWrite(R1_3, LOW);
  digitalWrite(R1_4, LOW);
}

void ioTask(void *pvParameters) {

  while (1) {

    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {

      data.d0  = digitalRead(I0_0);
      data.d1  = digitalRead(I0_1);
      data.d2  = digitalRead(I0_2);
      data.d3  = digitalRead(I0_3);
      data.d4  = digitalRead(I0_4);
      data.d6  = digitalRead(I0_6);
      data.d7  = digitalRead(I0_7);
      data.d8  = digitalRead(I0_8);

      data.d13 = digitalRead(I1_0);
      data.d14 = digitalRead(I1_1);
      data.d15 = digitalRead(I1_2);
      data.d16 = digitalRead(I1_3);
      data.d17 = digitalRead(I1_4);
      data.d18 = digitalRead(I1_5);

      data.a9  = analogRead(I0_9);
      data.a10 = analogRead(I0_10);
      data.a11 = analogRead(I0_11);
      data.a12 = analogRead(I0_12);

      xSemaphoreGive(dataMutex);
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void ethernetTask(void *pvParameters) {

  SPI.begin();
  Ethernet.begin(mac, ip);

  Serial.print("Master IP: ");
  Serial.println(Ethernet.localIP());

  while (1) {

    Ethernet.maintain();

    // Cable check
    if (Ethernet.linkStatus() == LinkOFF) {
      Serial.println("[NET] Cable disconnected");
      digitalWrite(Q1_2, HIGH);
      resetOutputs();
      client.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    // Connect
    if (!client.connected()) {

      Serial.println("[NET] Connecting...");

      client.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));

      if (!client.connect(slaveIP, PORT)) {
        Serial.println("[NET] Connect failed");
        continue;
      }

      Serial.println("[NET] Connected");
    }

    digitalWrite(Q1_2, LOW);
    
    IOData localData;

    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100))) {
      localData = data;
      xSemaphoreGive(dataMutex);
    }

    char buf[120];

    snprintf(buf, sizeof(buf),
      "D:%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d|A:%d,%d,%d,%d",
      localData.d0,localData.d1,localData.d2,localData.d3,
      localData.d4,localData.d6,localData.d7,localData.d8,
      localData.d13,localData.d14,localData.d15,localData.d16,
      localData.d17,localData.d18,
      localData.a9,localData.a10,localData.a11,localData.a12);

    if (client.println(buf) > 0) {
      Serial.print("[TX] ");
      Serial.println(buf);
    } else {
      Serial.println("[NET] Send failed");
      client.stop();
    }

    while (client.available()) {
      String msg = client.readStringUntil('\n');
      msg.trim();

      if (msg.length()) {
        Serial.print("[RX] ");
        Serial.println(msg);
        applySlaveInputs(msg);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ---------- SETUP ----------
void setup() {

  Serial.begin(115200);

  // Inputs
  pinMode(I0_0, INPUT); 
  pinMode(I0_1, INPUT);
  pinMode(I0_2, INPUT); 
  pinMode(I0_3, INPUT);
  pinMode(I0_4, INPUT); 
  pinMode(I0_6, INPUT);
  pinMode(I0_7, INPUT); 
  pinMode(I0_8, INPUT);

  pinMode(I1_0, INPUT); 
  pinMode(I1_1, INPUT);
  pinMode(I1_2, INPUT); 
  pinMode(I1_3, INPUT);
  pinMode(I1_4, INPUT); 
  pinMode(I1_5, INPUT);

  pinMode(I0_9, INPUT); 
  pinMode(I0_10, INPUT);
  pinMode(I0_11, INPUT); 
  pinMode(I0_12, INPUT);

  // Outputs from slave
  pinMode(R1_1, OUTPUT);
  pinMode(R1_2, OUTPUT);
  pinMode(R1_3, OUTPUT);
  pinMode(R1_4, OUTPUT);
  pinMode(Q1_2, OUTPUT); // Status LED

  dataMutex = xSemaphoreCreateMutex();

  xTaskCreatePinnedToCore(ioTask, "IO", 4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(ethernetTask, "ETH", 8192, NULL, 1, NULL, 0);

  Serial.println("MASTER STARTED");
}

void loop() {}
// In this code, the outputs in both the master and slave are based on the inputs from the master.


#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

//byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xD5, 0xEC }; // 

byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xD8, 0x84 };
IPAddress ip(192, 168, 1, 10);

IPAddress slaveIP(192, 168, 1, 20);
const uint16_t SLAVE_PORT = 5000;
EthernetClient client;
bool connected_flag  = false;

struct IOData {
  bool d0,d1,d2,d3,d4,d6,d7,d8;
  bool d13,d14,d15,d16,d17,d18;
  int a9,a10,a11,a12;
};

IOData data;
SemaphoreHandle_t dataMutex;

void applyOutputs() {

  digitalWrite(R1_1, data.d6);
  digitalWrite(R1_2, data.d13);
  digitalWrite(R1_3, data.d14);
  digitalWrite(R1_4, data.d15);
  digitalWrite(R1_5, data.d16);
  digitalWrite(R1_6, data.d17);
  digitalWrite(R1_7, data.d18);
  digitalWrite(R1_8, data.d0);

  digitalWrite(Q0_0, data.d1);
  digitalWrite(Q0_1, data.d2);
  digitalWrite(Q0_2, data.d3);
  digitalWrite(Q0_3, data.d4);
  digitalWrite(Q0_4, data.d7);
  digitalWrite(Q0_5, data.d8);

  analogWrite(A0_6, map(data.a9, 0, 2047, 0, 4095));
  analogWrite(A0_7, map(data.a10, 0, 2047, 0, 4095));
  analogWrite(A1_0, map(data.a11, 0, 2047, 0, 4095));
  analogWrite(A1_1, map(data.a12, 0, 2047, 0, 4095));
}

void resetOutputs() {

  digitalWrite(R1_1, LOW); 
  digitalWrite(R1_2, LOW);
  digitalWrite(R1_3, LOW); 
  digitalWrite(R1_4, LOW);
  digitalWrite(R1_5, LOW); 
  digitalWrite(R1_6, LOW);
  digitalWrite(R1_7, LOW); 
  digitalWrite(R1_8, LOW);

  digitalWrite(Q0_0, LOW); 
  digitalWrite(Q0_1, LOW);
  digitalWrite(Q0_2, LOW); 
  digitalWrite(Q0_3, LOW);
  digitalWrite(Q0_4, LOW); 
  digitalWrite(Q0_5, LOW);

  analogWrite(A0_6, 0);
  analogWrite(A0_7, 0);
  analogWrite(A1_0, 0);
  analogWrite(A1_1, 0);

}

void resetConnection() {
  Serial.println("[NET] Resetting connection...");
  client.stop();
  connected_flag = false;
  delay(200);
}

// input task 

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

// Ethernet task

void ethernetTask(void *pvParameters) {

  SPI.begin();
  Ethernet.begin(mac, ip);
  Serial.print("My IP: ");
  Serial.println(Ethernet.localIP());
  Serial.println("Ethernet started");

  while (1) {
    Ethernet.maintain();

    if (Ethernet.linkStatus() == LinkOFF) {
      Serial.println("[NET] Cable disconnected");
      resetOutputs();

      client.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    if (!client.connected()) {

      Serial.println("[NET] Connecting to slave...");

      client.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));

      if (client.connect(slaveIP, SLAVE_PORT)) {
        Serial.println("[NET] Connected!");
      } else {
        Serial.println("[NET] Connect failed");
        vTaskDelay(pdMS_TO_TICKS(1000));
        continue;
      }
    }

    IOData localData;

    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100))) {
      localData = data;
      xSemaphoreGive(dataMutex);
    }

    char buf[100];

    snprintf(buf, sizeof(buf),
      "D:%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d|A:%d,%d,%d,%d",
      localData.d0,  localData.d1,  localData.d2,  localData.d3,
      localData.d4,  localData.d6,  localData.d7,  localData.d8,
      localData.d13, localData.d14, localData.d15, localData.d16,
      localData.d17, localData.d18,
      localData.a9,  localData.a10, localData.a11, localData.a12);

    size_t written = client.println(buf);
    applyOutputs();

    if (written == 0) {
      Serial.println("[NET] Send failed → reconnect");
      client.stop();
      resetOutputs();
    } else {
      Serial.print("[TX] ");
      Serial.println(buf);
    }

    vTaskDelay(pdMS_TO_TICKS(100));  
    taskYIELD();
  }
}

void setup() {

  Serial.begin(115200);

  // input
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

  // Output 

  pinMode(R1_1, OUTPUT); 
  pinMode(R1_2, OUTPUT);
  pinMode(R1_3, OUTPUT); 
  pinMode(R1_4, OUTPUT);
  pinMode(R1_5, OUTPUT); 
  pinMode(R1_6, OUTPUT);
  pinMode(R1_7, OUTPUT); 
  pinMode(R1_8, OUTPUT);

  pinMode(Q0_0, OUTPUT); 
  pinMode(Q0_1, OUTPUT);
  pinMode(Q0_2, OUTPUT); 
  pinMode(Q0_3, OUTPUT);
  pinMode(Q0_4, OUTPUT); 
  pinMode(Q0_5, OUTPUT);

  pinMode(A0_6, OUTPUT); 
  pinMode(A0_7, OUTPUT);
  pinMode(A1_0, OUTPUT); 
  pinMode(A1_1, OUTPUT);

  dataMutex = xSemaphoreCreateMutex();

  xTaskCreatePinnedToCore(ioTask, "IO Task", 4096, NULL, 1, NULL, 1);
  xTaskCreatePinnedToCore(ethernetTask, "ETH Task", 8192, NULL, 1, NULL, 0);

  Serial.println("System started");
}

void loop() {
}

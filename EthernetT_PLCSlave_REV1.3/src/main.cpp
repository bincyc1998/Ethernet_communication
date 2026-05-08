// Ethernet code version 1.0
//  master recieves input data and send data to slave via Ethernet
// Slave listens on port 5000 and prints received data to serial and also give 24v output according to received data

#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

//byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xFA, 0xD4 };
// byte mac[] = { 0x10, 0x97, 0xBD, 0xCF, 0x03, 0xB0 };
// IPAddress ip(192, 168, 1, 20);

byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xD5, 0xEC };
IPAddress ip(172, 24, 102, 157);

const uint16_t SERVER_PORT = 5000;

EthernetServer server(SERVER_PORT);
EthernetClient client;

struct IOData {
  bool d0,d1,d2,d3,d4,d6,d7,d8;
  bool d13,d14,d15,d16,d17,d18;
  int a9,a10,a11,a12;
};

IOData data;
SemaphoreHandle_t dataMutex;

unsigned long lastDataTime = 0;
const unsigned long DATA_TIMEOUT = 2000;

int scaleAnalog(int val) {

  // Below 4mA → force 0
  if (val <= 400) return 0;

  // Above max → limit
  if (val >= 2041) return 4095;

  int out = map(val, 406, 2041, 0, 4095);
  return constrain(out, 0, 4095);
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

  //Serial.println(" Outputs OFF ");
}

void applyOutputs(IOData localData) {

  digitalWrite(R1_1, localData.d6);
  digitalWrite(R1_2, localData.d13);
  digitalWrite(R1_3, localData.d14);
  digitalWrite(R1_4, localData.d15);
  digitalWrite(R1_5, localData.d16);
  digitalWrite(R1_6, localData.d17);
  digitalWrite(R1_7, localData.d18);
  digitalWrite(R1_8, localData.d0);

  digitalWrite(Q0_0, localData.d1);
  digitalWrite(Q0_1, localData.d2);
  digitalWrite(Q0_2, localData.d3);
  digitalWrite(Q0_3, localData.d4);
  digitalWrite(Q0_4, localData.d7);
  digitalWrite(Q0_5, localData.d8);

  analogWrite(A0_6, scaleAnalog(data.a9));
  analogWrite(A0_7, scaleAnalog(data.a10));
  analogWrite(A1_0, scaleAnalog(data.a11));
  analogWrite(A1_1, scaleAnalog(data.a12));
}

bool parsePacket(String packet, IOData &outData) {

  int sepIdx = packet.indexOf("|A:");
  if (!packet.startsWith("D:") || sepIdx == -1) return false;

  String dPart = packet.substring(2, sepIdx);

  bool *dFields[] = {
    &outData.d0,&outData.d1,&outData.d2,&outData.d3,
    &outData.d4,&outData.d6,&outData.d7,&outData.d8,
    &outData.d13,&outData.d14,&outData.d15,&outData.d16,
    &outData.d17,&outData.d18
  };

  int idx = 0, start = 0;

  for (int i = 0; i <= dPart.length() && idx < 14; i++) {
    if (i == dPart.length() || dPart[i] == ',') {
      *dFields[idx++] = dPart.substring(start, i).toInt();
      start = i + 1;
    }
  }

  if (idx < 14) return false;

  String aPart = packet.substring(sepIdx + 3);
  int *aFields[] = { &outData.a9, &outData.a10, &outData.a11, &outData.a12 };

  idx = 0; start = 0;

  for (int i = 0; i <= aPart.length() && idx < 4; i++) {
    if (i == aPart.length() || aPart[i] == ',') {
      *aFields[idx++] = aPart.substring(start, i).toInt();
      start = i + 1;
    }
  }

  return (idx == 4);
}

// Ethernet task 
void ethernetTask(void *pvParameters) {

  Ethernet.begin(mac, ip);
  server.begin();
  Serial.println("Ethernet started");
  Serial.print("My IP: ");
  Serial.println(Ethernet.localIP());

  while (1) {
    Ethernet.maintain();

    if (Ethernet.linkStatus() == LinkOFF) {

      Serial.println("Cable disconnected → restarting");

      client.stop();
      Ethernet.begin(mac, ip);
      server.begin();


      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    if (!client || !client.connected()) {
      EthernetClient newClient = server.accept();

      if (newClient) {
        Serial.println("New client connected, closing old client if exists");
        client.stop();
        Serial.print("New client IP: ");
        Serial.println(newClient.remoteIP());
        client = newClient;

        Serial.print("Master connected: ");
        Serial.println(client.remoteIP());
      }
    }

    if (client && client.connected() && client.available()) {

      String msg = client.readStringUntil('\n');
      msg.trim();

      IOData tempData;

      if (parsePacket(msg, tempData)) {

        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50))) {
          data = tempData;
          xSemaphoreGive(dataMutex);
        }
        
        lastDataTime = millis();

        Serial.print("[RX] ");
        Serial.println(msg);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// Output task

void outputTask(void *pvParameters) {

  while (1) {

    IOData localData;

    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50))) {
      localData = data;
      xSemaphoreGive(dataMutex);
    }

    //applyOutputs(localData);
    if (millis() - lastDataTime > DATA_TIMEOUT) {
      resetOutputs();
    } else {
      applyOutputs(localData);
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void setup() {

  Serial.begin(115200);
  SPI.begin();

  // Outputs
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

  // tasks
  xTaskCreatePinnedToCore(ethernetTask, "ETH Task", 8192, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(outputTask, "OUT Task", 4096, NULL, 1, NULL, 1);

  lastDataTime = millis();
}

void loop() {
}

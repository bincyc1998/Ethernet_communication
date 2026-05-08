// modified ethernet code for 4 slave input and 4 master output control,
// if disconnection is detected output Q1_2 is set HIGH.

#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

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
  if (val <= 400) return 0;
  if (val >= 2041) return 4095;
  return constrain(map(val, 406, 2041, 0, 4095), 0, 4095);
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

void applyOutputs(IOData d) {

  digitalWrite(R1_1, d.d6);
  digitalWrite(R1_2, d.d13);
  digitalWrite(R1_3, d.d14);
  digitalWrite(R1_4, d.d15);
  digitalWrite(R1_5, d.d16);
  digitalWrite(R1_6, d.d17);
  digitalWrite(R1_7, d.d18);
  digitalWrite(R1_8, d.d0);

  digitalWrite(Q0_0, d.d1);
  digitalWrite(Q0_1, d.d2);
  digitalWrite(Q0_2, d.d3);
  digitalWrite(Q0_3, d.d4);
  digitalWrite(Q0_4, d.d7);
  digitalWrite(Q0_5, d.d8);

  analogWrite(A0_6, scaleAnalog(d.a9));
  analogWrite(A0_7, scaleAnalog(d.a10));
  analogWrite(A1_0, scaleAnalog(d.a11));
  analogWrite(A1_1, scaleAnalog(d.a12));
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

  int *aFields[] = {
    &outData.a9, &outData.a10, &outData.a11, &outData.a12
  };

  idx = 0; start = 0;

  for (int i = 0; i <= aPart.length() && idx < 4; i++) {
    if (i == aPart.length() || aPart[i] == ',') {
      *aFields[idx++] = aPart.substring(start, i).toInt();
      start = i + 1;
    }
  }

  return (idx == 4);
}

void ethernetTask(void *pvParameters) {

  Ethernet.begin(mac, ip);
  server.begin();

  Serial.print("Slave IP: ");
  Serial.println(Ethernet.localIP());

  while (1) {

    Ethernet.maintain();

    if (Ethernet.linkStatus() == LinkOFF) {
      Serial.println("[NET] Cable disconnected");
      resetOutputs();
      digitalWrite(Q1_2, HIGH);
      client.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }

    if (!client || !client.connected()) {
      EthernetClient newClient = server.accept();

      if (newClient) {
        client.stop();
        client = newClient;

        Serial.print("Master connected: ");
        Serial.println(client.remoteIP());
      }
    }

    digitalWrite(Q1_2, LOW);

    if (client && client.available()) {

      String msg = client.readStringUntil('\n');
      msg.trim();

      IOData temp;

      if (parsePacket(msg, temp)) {

        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50))) {
          data = temp;
          xSemaphoreGive(dataMutex);
        }

        lastDataTime = millis();

        Serial.print("[RX] ");
        Serial.println(msg);
      }
    }

    IOData localData;

    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50))) {
      localData = data;
      xSemaphoreGive(dataMutex);
    }

    if (millis() - lastDataTime > DATA_TIMEOUT) {
      resetOutputs();
    } else {
      applyOutputs(localData);
    }

    if (client && client.connected()) {

      bool s0 = digitalRead(I0_0);
      bool s1 = digitalRead(I0_1);
      bool s2 = digitalRead(I0_2);
      bool s3 = digitalRead(I0_3);

      char buf[40];
      snprintf(buf, sizeof(buf), "S:%d,%d,%d,%d", s0, s1, s2, s3);

      client.println(buf);

      Serial.print("[TX] ");
      Serial.println(buf);
    }

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void setup() {

  Serial.begin(115200);
  SPI.begin();

  // Inputs 
  pinMode(I0_0, INPUT);
  pinMode(I0_1, INPUT);
  pinMode(I0_2, INPUT);
  pinMode(I0_3, INPUT);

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
  pinMode(Q1_2, OUTPUT); // Status LED

  
  pinMode(A0_6, OUTPUT); 
  pinMode(A0_7, OUTPUT);
  pinMode(A1_0, OUTPUT); 
  pinMode(A1_1, OUTPUT);

  dataMutex = xSemaphoreCreateMutex();

  xTaskCreatePinnedToCore(ethernetTask, "ETH Task", 8192, NULL, 1, NULL, 0);

  lastDataTime = millis();

  Serial.println("SLAVE READY");
}

void loop() {}
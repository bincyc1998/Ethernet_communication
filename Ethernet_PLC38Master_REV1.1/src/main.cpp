// Basic ethernet communication implementation between two plcs

#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>

byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xD8, 0x84 };
IPAddress ip(192, 168, 1, 10);

IPAddress slaveIP(192, 168, 1, 20);
const uint16_t SLAVE_PORT = 5000;

const unsigned long SEND_INTERVAL = 500;

EthernetClient client;
unsigned long lastSendTime = 0;

struct IOData {

  bool d0;
  bool d1;
  bool d2;
  bool d3;
  bool d4;
  bool d6;
  bool d7;
  bool d8;

  bool d13;
  bool d14;
  bool d15;
  bool d16;
  bool d17;
  bool d18;

  int a9;
  int a10;
  int a11;
  int a12;
};

IOData data;

void initEthernet() {
  Serial.println("Initializing Ethernet...");
  for (int attempt = 1; attempt <= 5; attempt++) {
    Ethernet.begin(mac, ip);
    delay(1000);
    if (Ethernet.localIP() != IPAddress(255, 255, 255, 255)) {
      Serial.print("Ethernet OK – IP: ");
      Serial.println(Ethernet.localIP());
      return;
    }
    Serial.print("Attempt ");
    Serial.print(attempt);
    Serial.println(" failed, retrying...");
  }
  Serial.println("ERROR: Ethernet init failed!");
}

void setup() {
  Serial.begin(115200);

  pinMode(I0_0, INPUT);
  pinMode(I0_1, INPUT);
  pinMode(I0_2, INPUT);
  pinMode(I0_3, INPUT); 
  pinMode(I0_4, INPUT);
  pinMode(I0_6, INPUT);
  pinMode(I0_7, INPUT);
  pinMode(I0_8, INPUT);

  pinMode(I0_9, INPUT);
  pinMode(I0_10, INPUT);
  pinMode(I0_11, INPUT);
  pinMode(I0_12, INPUT);

  pinMode(I1_0, INPUT);
  pinMode(I1_1, INPUT);
  pinMode(I1_2, INPUT);
  pinMode(I1_3, INPUT);
  pinMode(I1_4, INPUT);
  pinMode(I1_5, INPUT);

  delay(500);
  Serial.println("\n=== Ethernet Master (ESP32 PLC38 AR) ===");
  initEthernet();
  Serial.println("Master ready. Sending inputs every 500 ms.");
}

void loop() {
  if (Ethernet.hardwareStatus() == EthernetNoHardware) {
    Serial.println("ERROR: Ethernet hardware not found!");
    delay(2000);
    return;
  }
  if (Ethernet.linkStatus() == LinkOFF) {
    Serial.println("WARNING: Ethernet cable disconnected!");
    delay(1000);
    return;
  }

  if (!client.connected()) {
    client.stop();
    Serial.print("Connecting to slave ");
    Serial.print(slaveIP);
    Serial.print(":");
    Serial.print(SLAVE_PORT);
    Serial.println(" ...");

    if (client.connect(slaveIP, SLAVE_PORT)) {
      Serial.println("Connected to slave!");
    } else {
      Serial.println("Connection failed, retrying in 2 s...");
      delay(2000);
      return;
    }
  }

  unsigned long now = millis();
  if (now - lastSendTime >= SEND_INTERVAL) {
    lastSendTime = now;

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

    String packet = "D:";
    packet += data.d0;  packet += ",";
    packet += data.d1;  packet += ",";
    packet += data.d2;  packet += ",";
    packet += data.d3;  packet += ",";
    packet += data.d4;  packet += ",";
    packet += data.d6;  packet += ",";
    packet += data.d7;  packet += ",";
    packet += data.d8;  packet += ",";
    packet += data.d13; packet += ",";
    packet += data.d14; packet += ",";
    packet += data.d15; packet += ",";
    packet += data.d16; packet += ",";
    packet += data.d17; packet += ",";
    packet += data.d18;
    packet += "|A:";
    packet += data.a9;  packet += ",";
    packet += data.a10; packet += ",";
    packet += data.a11; packet += ",";
    packet += data.a12;

    client.println(packet);
    Serial.print("[TX] ");
    Serial.println(packet);
  }

  while (client.available()) {
    String reply = client.readStringUntil('\n');
    reply.trim();
    if (reply.length() > 0) {
      Serial.print("[RX] ");
      Serial.println(reply);
    }
  }
}
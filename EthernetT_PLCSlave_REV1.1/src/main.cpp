

#include <Arduino.h>
#include <SPI.h>
#include <Ethernet.h>


byte mac[] = { 0x44, 0x17, 0x93, 0xDC, 0xFA, 0xD4 };


IPAddress ip(192, 168, 1, 20);

const uint16_t SERVER_PORT = 5000;
// ------------------------------------------------------------

EthernetServer server(SERVER_PORT);
EthernetClient client;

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

// ---- Initialize Ethernet with retries ----------------------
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

// ---- Arduino setup -----------------------------------------
void setup() {
  Serial.begin(115200);
  // Relay outputs
  pinMode(R1_1, OUTPUT);
  pinMode(R1_2, OUTPUT);
  pinMode(R1_3, OUTPUT);
  pinMode(R1_4, OUTPUT);
  pinMode(R1_5, OUTPUT);
  pinMode(R1_6, OUTPUT);
  pinMode(R1_7, OUTPUT);
  pinMode(R1_8, OUTPUT);

  // Digital outputs
  pinMode(Q0_0, OUTPUT);
  pinMode(Q0_1, OUTPUT);
  pinMode(Q0_2, OUTPUT); 
  pinMode(Q0_3, OUTPUT);
  pinMode(Q0_4, OUTPUT);
  pinMode(Q0_5, OUTPUT);

  // PWM outputs (analog simulation)
  pinMode(A0_6, OUTPUT);
  pinMode(A0_7, OUTPUT);
  pinMode(A1_0, OUTPUT);
  pinMode(A1_1, OUTPUT);

  delay(500);
  Serial.println("\n=== Ethernet Slave (ESP32 PLC38 AR) ===");
  initEthernet();
  server.begin();
  Serial.print("TCP server listening on port ");
  Serial.println(SERVER_PORT);
  Serial.println("Slave ready. Waiting for master...");
}


bool parsePacket(const String &packet) {
  // Must start with "D:" and contain "|A:"
  int sepIdx = packet.indexOf("|A:");
  if (!packet.startsWith("D:") || sepIdx == -1) return false;

  // --- Digital section ---
  String dPart = packet.substring(2, sepIdx);   // strip "D:"
  bool *dFields[] = {
    &data.d0,  &data.d1,  &data.d2,  &data.d3,
    &data.d4,  &data.d6,  &data.d7,  &data.d8,
    &data.d13, &data.d14, &data.d15, &data.d16,
    &data.d17, &data.d18
  };
  int dIdx = 0;
  int start = 0;
  for (int i = 0; i <= (int)dPart.length() && dIdx < 14; i++) {
    if (i == (int)dPart.length() || dPart[i] == ',') {
      *dFields[dIdx++] = (bool)dPart.substring(start, i).toInt();
      start = i + 1;
    }
  }
  if (dIdx < 14) return false;

  // --- Analog section ---
  String aPart = packet.substring(sepIdx + 3);  // strip "|A:"
  int *aFields[] = { &data.a9, &data.a10, &data.a11, &data.a12 };
  int aIdx = 0;
  start = 0;
  for (int i = 0; i <= (int)aPart.length() && aIdx < 4; i++) {
    if (i == (int)aPart.length() || aPart[i] == ',') {
      *aFields[aIdx++] = aPart.substring(start, i).toInt();
      start = i + 1;
    }
  }
  return (aIdx == 4);
}

// ---- Apply parsed IO data to physical outputs --------------
void applyOutputs() {
  // -------- RELAY OUTPUTS (mapped to master digital inputs) --------
  digitalWrite(R1_1, data.d6);
  digitalWrite(R1_2, data.d13);
  digitalWrite(R1_3, data.d14);
  digitalWrite(R1_4, data.d15);
  digitalWrite(R1_5, data.d16);
  digitalWrite(R1_6, data.d17);
  digitalWrite(R1_7, data.d18);
  digitalWrite(R1_8, data.d0);

  // -------- DIGITAL OUTPUTS --------
  digitalWrite(Q0_0, data.d1);
  digitalWrite(Q0_1, data.d2);
  digitalWrite(Q0_2, data.d3);
  digitalWrite(Q0_3, data.d4);
  digitalWrite(Q0_4, data.d7);
  digitalWrite(Q0_5, data.d8);

  // -------- ANALOG OUTPUTS (PWM, scaled from master 12-bit ADC range) --------
  analogWrite(A0_6, map(data.a9, 0, 2047, 0, 4095));
  analogWrite(A0_7, map(data.a10, 0, 2047, 0, 4095));
  analogWrite(A1_0, map(data.a11, 0, 2047, 0, 4095));
  analogWrite(A1_1, map(data.a12, 0, 2047, 0, 4095));

}

// ---- Arduino loop ------------------------------------------
void loop() {
  // Hardware / cable diagnostics
  if (Ethernet.hardwareStatus() == EthernetNoHardware) {
    Serial.println("ERROR: Ethernet hardware not found!");
    delay(1000);
    return;
  }
  if (Ethernet.linkStatus() == LinkOFF) {
    Serial.println("WARNING: Ethernet cable disconnected!");
    delay(1000);
    return;
  }

  // Accept a new connection if no active client
  if (!client || !client.connected()) {
    EthernetClient newClient = server.accept();
    if (newClient) {
      client.stop();          // clean up previous connection
      client = newClient;
      Serial.print("Master connected from: ");
      Serial.println(client.remoteIP());
    }
  }

  // Process incoming data from the connected master
  if (client && client.connected() && client.available()) {
    String msg = client.readStringUntil('\n');
    msg.trim();
    if (msg.length() > 0) {
      Serial.print("[RX] ");
      Serial.println(msg);

      if (parsePacket(msg)) {
        applyOutputs();
      } else {
        Serial.println("  WARNING: malformed packet, ignored.");
      }
    }
  }
}
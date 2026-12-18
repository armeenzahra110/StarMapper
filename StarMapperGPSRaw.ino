// StarMapper Pro v3 - GPS raw NMEA dump
// GPS TX -> GPIO 18, 9600 baud
// Serial Monitor must be set to 115200
//
// Prints every sentence the GPS module sends, and a decoded
// summary every 15 seconds. Leave it running. Do not unplug.

#define GPS_RX 18

HardwareSerial GPS(1);

String line = "";
String lastGGA = "";
unsigned long lastSummary = 0;
unsigned long charCount = 0;
unsigned long ggaCount = 0;

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println("=== StarMapper GPS raw NMEA dump ===");
  Serial.println("GPS TX -> GPIO 18, 9600 baud");
  Serial.println("Leave running 20 minutes. Do not unplug.");
  Serial.println();

  GPS.begin(9600, SERIAL_8N1, GPS_RX, -1);
  lastSummary = millis();
}

void printSummary() {
  Serial.println();
  Serial.println("---------- summary ----------");
  Serial.print("running    : "); Serial.print(millis() / 1000); Serial.println(" s");
  Serial.print("characters : "); Serial.println(charCount);
  Serial.print("GGA lines  : "); Serial.println(ggaCount);

  if (ggaCount == 0) {
    Serial.println("no GGA sentence seen yet");
    Serial.println("-----------------------------");
    Serial.println();
    return;
  }

  // $xxGGA,time,lat,N/S,lon,E/W,fixQuality,numSats,...
  String f[16];
  for (int i = 0; i < 16; i++) f[i] = "";
  int idx = 0, from = 0;
  for (int i = 0; i <= (int)lastGGA.length() && idx < 16; i++) {
    if (i == (int)lastGGA.length() || lastGGA.charAt(i) == ',') {
      f[idx++] = lastGGA.substring(from, i);
      from = i + 1;
    }
  }

  Serial.print("fix quality: ");
  Serial.print(f[6]);
  if (f[6] == "0" || f[6].length() == 0) Serial.println("   <-- NO FIX");
  else                                   Serial.println("   <-- FIX!");

  Serial.print("satellites : "); Serial.println(f[7]);
  Serial.print("latitude   : "); Serial.print(f[2]); Serial.print(" "); Serial.println(f[3]);
  Serial.print("longitude  : "); Serial.print(f[4]); Serial.print(" "); Serial.println(f[5]);
  Serial.println("-----------------------------");
  Serial.println();
}

void loop() {
  while (GPS.available()) {
    char c = GPS.read();
    charCount++;

    if (c == '\n') {
      line.trim();
      if (line.length() > 0) {
        Serial.println(line);
        if (line.startsWith("$GPGGA") || line.startsWith("$GNGGA")) {
          ggaCount++;
          lastGGA = line;
        }
      }
      line = "";
    } else if (c != '\r') {
      if (line.length() < 120) line += c;
    }
  }

  if (millis() - lastSummary >= 15000) {
    lastSummary = millis();
    printSummary();
  }
}

// StarMapper Pro v3 - GPS antenna verdict test
//
// GPS TX -> GPIO 18, 9600 baud.  Serial Monitor: 115200.
//
// This does not wait for a fix. It reports how many satellites the
// receiver can SEE and how strong they are. A working antenna lists
// satellites with signal strengths within a minute or two outdoors,
// long before it has enough of them to calculate a position.
//
// Run it OUTSIDE, patch antenna facing up, for at least 5 minutes.

#define GPS_RX 18

HardwareSerial GPS(1);

String line = "";
unsigned long lastReport = 0;

int  inViewNow     = 0;   // satellites listed in the latest GSV set
int  bestInViewEver = 0;  // most ever listed at one time
int  maxSnrEver    = 0;   // strongest signal seen since power on
unsigned long ggaCount  = 0;
unsigned long charCount = 0;
String antennaText = "(no antenna message)";

// split a sentence on commas into f[0..n-1]; returns how many fields
int split(const String& s, String* f, int maxF) {
  int n = 0, from = 0;
  for (int i = 0; i <= (int)s.length() && n < maxF; i++) {
    if (i == (int)s.length() || s.charAt(i) == ',') {
      f[n++] = s.substring(from, i);
      from = i + 1;
    }
  }
  return n;
}

void handleGSV(const String& s) {
  String f[24];
  int n = split(s, f, 24);
  if (n < 4) return;

  inViewNow = f[3].toInt();
  if (inViewNow > bestInViewEver) bestInViewEver = inViewNow;

  // satellites come in groups of four: prn, elevation, azimuth, snr
  for (int i = 4; i + 3 < n; i += 4) {
    String snrField = f[i + 3];
    int star = snrField.indexOf('*');
    if (star >= 0) snrField = snrField.substring(0, star);
    int snr = snrField.toInt();
    if (snr > maxSnrEver) maxSnrEver = snr;
  }
}

void report() {
  Serial.println();
  Serial.println("================ REPORT ================");
  Serial.print("running           : ");
  Serial.print(millis() / 1000);
  Serial.println(" s");
  Serial.print("characters from GPS: "); Serial.println(charCount);
  Serial.print("GGA sentences      : "); Serial.println(ggaCount);
  Serial.print("antenna message    : "); Serial.println(antennaText);
  Serial.print("satellites in view : "); Serial.println(bestInViewEver);
  Serial.print("strongest signal   : ");
  Serial.print(maxSnrEver);
  Serial.println(" dB-Hz");
  Serial.println("----------------------------------------");

  if (charCount == 0) {
    Serial.println("VERDICT: nothing arriving on GPIO 18.");
    Serial.println("         This is a wiring or power problem,");
    Serial.println("         not an antenna problem.");
  } else if (bestInViewEver == 0) {
    Serial.println("VERDICT: receiver works, but has never listed a");
    Serial.println("         single satellite. No radio signal is");
    Serial.println("         reaching it. Antenna path.");
    Serial.println("         (Only valid if run OUTSIDE under open sky.)");
  } else if (maxSnrEver < 20) {
    Serial.println("VERDICT: satellites ARE being seen, but weakly.");
    Serial.println("         The antenna works. The problem is siting,");
    Serial.println("         obstruction, or it needs more time.");
  } else {
    Serial.println("VERDICT: antenna is working properly.");
    Serial.println("         Strong signals present. A fix will follow");
    Serial.println("         once 4 satellites are locked. Be patient.");
  }
  Serial.println("========================================");
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println("=== GPS antenna verdict test ===");
  Serial.println("Run OUTSIDE, patch facing up, 5 minutes minimum.");
  Serial.println("A report prints every 20 seconds.");
  Serial.println();

  GPS.begin(9600, SERIAL_8N1, GPS_RX, -1);
  lastReport = millis();
}

void loop() {
  while (GPS.available()) {
    char c = GPS.read();
    charCount++;

    if (c == '\n') {
      line.trim();
      if (line.length() > 0) {
        if (line.indexOf("GSV") == 3)        handleGSV(line);
        else if (line.indexOf("GGA") == 3)   ggaCount++;
        else if (line.startsWith("$GPTXT")) {
          int last = line.lastIndexOf(',');
          int star = line.indexOf('*');
          if (last >= 0 && star > last) antennaText = line.substring(last + 1, star);
        }
      }
      line = "";
    } else if (c != '\r') {
      if (line.length() < 160) line += c;
    }
  }

  if (millis() - lastReport >= 20000) {
    lastReport = millis();
    report();
  }
}

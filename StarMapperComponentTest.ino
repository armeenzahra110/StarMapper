// StarMapper Pro v3 - full component test v3  (SH1106 screen)
// v3: saturated readings are flagged and never logged
//
// Boots, tests every subsystem in turn, prints a pass/fail table,
// then runs live with the light sensor auto-ranging.
//
// Libraries (Arduino IDE -> Library Manager):
//   Adafruit SH110X, Adafruit GFX, Adafruit BusIO
//   Adafruit TSL2591 Library
//   Adafruit INA219
//   SdFat  (Bill Greiman)
//   TinyGPSPlus  (Mikal Hart)

#include <Wire.h>
#include <SPI.h>
#include <SdFat.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <Adafruit_TSL2591.h>
#include <Adafruit_INA219.h>
#include <TinyGPSPlus.h>

#define I2C_SDA 8
#define I2C_SCL 9
#define SD_CS   10
#define SD_SCK  12
#define SD_MOSI 4
#define SD_MISO 13
#define GPS_RX  18
#define BTN_A   5
#define BTN_B   14
#define LED_R   15
#define LED_G   6
#define LED_B   7
#define LOGFILE "/starmapper.csv"

Adafruit_SH1106G oled(128, 64, &Wire, -1);
Adafruit_TSL2591 tsl(2591);
Adafruit_INA219  ina;
SdFs             sd;
FsFile           logFile;
TinyGPSPlus      gps;
HardwareSerial   GPSser(1);

bool okOled=false, okTsl=false, okIna=false, okSd=false, okGps=false;
bool okBtnA=false, okBtnB=false;
bool logging=false;
unsigned long lastSample=0, lastAutoLog=0;
float lux=0, busV=0, mA=0;
bool saturated=false;                  // true when a channel hit 0xFFFF

// ---- light sensor auto-ranging -------------------------------------
const tsl2591Gain_t GAINS[] = { TSL2591_GAIN_LOW, TSL2591_GAIN_MED,
                                TSL2591_GAIN_HIGH, TSL2591_GAIN_MAX };
const char* GAIN_NAME[]     = { "1x", "25x", "428x", "9876x" };
int gainIdx = 1;                       // start on medium

void applyGain() {
  tsl.setGain(GAINS[gainIdx]);
  tsl.setTiming(TSL2591_INTEGRATIONTIME_300MS);
}

// returns the raw full-spectrum count, sets lux as a side effect
uint16_t readLight() {
  uint32_t lum = tsl.getFullLuminosity();
  uint16_t ir = lum >> 16, full = lum & 0xFFFF;

  // overflow guard: calculateLux returns -1 when a channel saturates
  saturated = (full == 0xFFFF || ir == 0xFFFF);
  if (saturated) {
    lux = -1;
    if (gainIdx > 0) { gainIdx--; applyGain(); }
    return full;
  }

  lux = tsl.calculateLux(full, ir);
  if (full >= 36000 && gainIdx > 0)        { gainIdx--; applyGain(); }
  else if (full < 500 && gainIdx < 3)      { gainIdx++; applyGain(); }
  return full;
}

void led(bool r, bool g, bool b) {
  digitalWrite(LED_R, r); digitalWrite(LED_G, g); digitalWrite(LED_B, b);
}

// ---- helpers used by the test ---------------------------------------
int i2cScan() {
  int n = 0;
  Serial.print("  addresses found:");
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) {
      Serial.print(" 0x"); Serial.print(a, HEX); n++;
    }
  }
  if (n == 0) Serial.print(" none");
  Serial.println();
  return n;
}

bool waitButton(int pin, const char* name, unsigned long ms) {
  Serial.print("  press button "); Serial.print(name);
  Serial.print(" within "); Serial.print(ms / 1000); Serial.println(" s ...");
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    if (digitalRead(pin) == LOW) {
      Serial.println("  got it");
      while (digitalRead(pin) == LOW) delay(10);
      return true;
    }
    delay(10);
  }
  Serial.println("  nothing");
  return false;
}

void line(const char* label, bool ok) {
  Serial.print("  ");
  Serial.print(label);
  for (int i = strlen(label); i < 14; i++) Serial.print('.');
  Serial.println(ok ? " ok" : " FAIL");
}

// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1800);
  Serial.println();
  Serial.println("StarMapper component test v1");
  Serial.println("============================");

  pinMode(LED_R, OUTPUT); pinMode(LED_G, OUTPUT); pinMode(LED_B, OUTPUT);
  pinMode(BTN_A, INPUT_PULLUP); pinMode(BTN_B, INPUT_PULLUP);

  Serial.println("[1] status light - watch for red, green, blue");
  led(1,0,0); delay(700);
  led(0,1,0); delay(700);
  led(0,0,1); delay(700);
  led(1,1,0);

  Serial.println("[2] I2C bus");
  Wire.begin(I2C_SDA, I2C_SCL);
  i2cScan();
  Serial.println("  expecting 0x29 sensor, 0x3C screen, 0x40 current");

  Serial.println("[3] screen");
  okOled = oled.begin(0x3C, true);
  if (okOled) {
    oled.clearDisplay(); oled.setTextSize(1);
    oled.setTextColor(SH110X_WHITE); oled.setCursor(0,0);
    oled.println("StarMapper v3");
    oled.println("self test...");
    oled.display();
    Serial.println("  look at the screen - it should say self test");
  }

  Serial.println("[4] light sensor");
  okTsl = tsl.begin();
  if (okTsl) {
    applyGain();
    uint16_t full = readLight();
    Serial.print("  lux "); Serial.print(lux, 2);
    Serial.print("  raw "); Serial.print(full);
    Serial.print("  gain "); Serial.println(GAIN_NAME[gainIdx]);
    Serial.println("  cover it with a hand - the number should drop");
  }

  Serial.println("[5] current sensor");
  okIna = ina.begin();
  if (okIna) {
    busV = ina.getBusVoltage_V(); mA = ina.getCurrent_mA();
    Serial.print("  "); Serial.print(busV, 2); Serial.print(" V  ");
    Serial.print(mA, 1); Serial.println(" mA");
    Serial.println("  0 mA is normal until it is wired in series");
  }

  Serial.println("[6] GPS - listening 6 s");
  GPSser.begin(9600, SERIAL_8N1, GPS_RX, -1);
  unsigned long t0 = millis(); long chars = 0;
  while (millis() - t0 < 6000) {
    while (GPSser.available()) { gps.encode(GPSser.read()); chars++; }
  }
  okGps = chars > 100;
  Serial.print("  "); Serial.print(chars); Serial.println(" characters received");
  Serial.print("  satellites in view: ");
  Serial.println((unsigned long)gps.satellites.value());
  Serial.println("  characters but no fix is normal indoors");

  Serial.println("[7] SD card");
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  okSd = sd.begin(SdSpiConfig(SD_CS, SHARED_SPI, SD_SCK_MHZ(1)));
  if (!okSd) { sd.initErrorPrint(&Serial); }
  else {
    if (!sd.exists(LOGFILE) && logFile.open(LOGFILE, O_WRITE | O_CREAT)) {
      logFile.println("date,time_utc,lat,lon,lux,raw_full,gain,volts,milliamps,trigger");
      logFile.close();
      Serial.println("  header row written");
    }
    if (logFile.open(LOGFILE, O_WRITE | O_CREAT | O_APPEND)) {
      logFile.println("# self test");
      logFile.close();
      Serial.println("  wrote a test line");
    } else okSd = false;
  }

  Serial.println("[8] buttons");
  okBtnA = waitButton(BTN_A, "A", 10000);
  okBtnB = waitButton(BTN_B, "B", 10000);

  Serial.println();
  Serial.println("RESULT");
  line("screen",        okOled);
  line("light sensor",  okTsl);
  line("current sens",  okIna);
  line("GPS",           okGps);
  line("SD card",       okSd);
  line("button A",      okBtnA);
  line("button B",      okBtnB);
  Serial.println();

  bool all = okOled && okTsl && okIna && okGps && okSd && okBtnA && okBtnB;
  Serial.println(all ? "all subsystems responding" : "something above needs attention");
  Serial.println();
  Serial.println("now running live.  A = log one reading.  B = start/stop logging.");
  Serial.println();
  led(all ? 0 : 1, all ? 1 : 0, 0);
}

// ---------------------------------------------------------------------
void writeLine(const char* why) {
  if (!okSd) { Serial.println("no card - not logged"); return; }

  // take the reading first; a saturated one is not worth logging
  uint16_t full = readLight();
  if (saturated) {
    Serial.println("saturated - not logged (gain stepped down, try again)");
    return;
  }

  led(0,0,1);
  if (logFile.open(LOGFILE, O_WRITE | O_CREAT | O_APPEND)) {
    char buf[200];
    if (gps.location.isValid())
      snprintf(buf, sizeof(buf),
        "%04d-%02d-%02d,%02d:%02d:%02d,%.6f,%.6f,%.4f,%u,%s,%.2f,%.1f,%s",
        gps.date.year(), gps.date.month(), gps.date.day(),
        gps.time.hour(), gps.time.minute(), gps.time.second(),
        gps.location.lat(), gps.location.lng(),
        lux, full, GAIN_NAME[gainIdx], busV, mA, why);
    else
      snprintf(buf, sizeof(buf), ",,,,%.4f,%u,%s,%.2f,%.1f,%s",
        lux, full, GAIN_NAME[gainIdx], busV, mA, why);
    logFile.println(buf);
    logFile.close();
    Serial.print("logged: "); Serial.println(buf);
  } else Serial.println("could not open the log file");
  delay(80);
}

void loop() {
  while (GPSser.available()) gps.encode(GPSser.read());

  static bool wasA=false, wasB=false;
  bool a = (digitalRead(BTN_A) == LOW);
  bool b = (digitalRead(BTN_B) == LOW);
  if (a && !wasA) writeLine("manual");
  if (b && !wasB) { logging = !logging;
                    Serial.println(logging ? "logging ON" : "logging OFF"); }
  wasA = a; wasB = b;

  if (logging && millis() - lastAutoLog > 5000) {
    lastAutoLog = millis(); writeLine("auto");
  }

  if (millis() - lastSample > 1000) {
    lastSample = millis();
    uint16_t full = 0;
    if (okTsl) full = readLight();
    if (okIna) { busV = ina.getBusVoltage_V(); mA = ina.getCurrent_mA(); }
    bool fix = gps.location.isValid();

    if (okOled) {
      oled.clearDisplay(); oled.setCursor(0,0);
      oled.print("lux  "); oled.println(lux, 3);
      oled.print("gain "); oled.println(GAIN_NAME[gainIdx]);
      oled.print("sats "); oled.println((unsigned long)gps.satellites.value());
      if (fix) { oled.println(gps.location.lat(), 5);
                 oled.println(gps.location.lng(), 5); }
      else     { oled.println("no fix yet"); oled.println(); }
      oled.println(logging ? "LOGGING" : "idle");
      oled.display();
    }

    Serial.print("lux="); Serial.print(lux, 4);
    Serial.print("  raw="); Serial.print(full);
    Serial.print("  gain="); Serial.print(GAIN_NAME[gainIdx]);
    Serial.print("  sats="); Serial.print((unsigned long)gps.satellites.value());
    Serial.print("  fix="); Serial.print(fix ? "yes" : "no");
    Serial.print("  "); Serial.print(busV, 2); Serial.print("V ");
    Serial.print(mA, 1); Serial.print("mA  ");
    Serial.println(logging ? "LOGGING" : "idle");

    if (!logging) led(fix ? 0 : 1, 1, 0);
  }
  delay(10);
}

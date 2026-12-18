// StarMapper Pro v3 - dump the SD log to the serial monitor
//
// Prints the whole CSV so it can be copied out of the Serial Monitor.
// Changes nothing on the card - read only.
//
// Serial Monitor must be set to 115200.
// Needs the SdFat library (Bill Greiman), same as the logging sketch.

#include <SPI.h>
#include <SdFat.h>

#define SD_CS   10
#define SD_SCK  12
#define SD_MOSI 4
#define SD_MISO 13

#define LOGFILE "/starmapper.csv"

SdFat   sd;
FsFile  f;

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println();
  Serial.println("=== StarMapper SD card dump ===");
  Serial.println();

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  if (!sd.begin(SdSpiConfig(SD_CS, SHARED_SPI, SD_SCK_MHZ(1)))) {
    Serial.println("SD card NOT found");
    sd.initErrorPrint(&Serial);
    return;
  }
  Serial.println("card ok");
  Serial.println();

  Serial.println("--- files on the card ---");
  sd.ls(&Serial, LS_SIZE);
  Serial.println();

  if (!f.open(LOGFILE, O_READ)) {
    Serial.print("could not open ");
    Serial.println(LOGFILE);
    Serial.println("check the filename in the list above");
    return;
  }

  Serial.print("file size: ");
  Serial.print((unsigned long)f.fileSize());
  Serial.println(" bytes");
  Serial.println();
  Serial.println("----- BEGIN CSV -----");

  unsigned long lines = 0;
  int c;
  while ((c = f.read()) >= 0) {
    Serial.write((char)c);
    if (c == '\n') lines++;
  }
  f.close();

  Serial.println();
  Serial.println("----- END CSV -----");
  Serial.print("lines: ");
  Serial.println(lines);
}

void loop() {}
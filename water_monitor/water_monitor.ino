#include <SoftwareSerial.h>

SoftwareSerial esp(2, 3);   // RX = pin 2, TX = pin 3 (ESP8266)

const int TURBIDITY_PIN = A0;
const int TDS_PIN = A1;
const int PH_PIN = A2;      // pH board er "Po" pin

// pH calibration
float phRefValue = 7.00;    // jei solution diye calibrate korlen tar pH
float phRefVoltage = 2.495; // oi solution e Serial Monitor e dekhano voltage
float phSlope = 0.18;       // prati 1 pH e voltage bodol (buffer diye ber kora jay)

float clearVoltage = 3.52;  // porishkar panite turbidity voltage
float tdsFactor = 1.0;      // TDS calibration (TDS pen er man / sensor er man)
float waterTemp = 25.0;     // DS18B20 theke asbe; sensor na pele 25 C

// ---- DS18B20 (data = pin D4), kono library lagbe na ----
const byte OW_BIT = _BV(4);                     // D4 = PORTD er bit 4

inline void owLow()     { PORTD &= ~OW_BIT; DDRD |= OW_BIT; }
inline void owRelease() { DDRD &= ~OW_BIT; }    // 4.7k resistor line ke HIGH kore

bool owReset() {
  owLow();
  delayMicroseconds(480);
  noInterrupts();
  owRelease();
  delayMicroseconds(70);
  bool present = !(PIND & OW_BIT);
  interrupts();
  delayMicroseconds(410);
  return present;
}

void owWrite(byte value) {
  for (byte i = 0; i < 8; i++) {
    bool one = value & (1 << i);
    noInterrupts();
    owLow();
    delayMicroseconds(one ? 6 : 60);
    owRelease();
    interrupts();
    delayMicroseconds(one ? 64 : 10);
  }
}

byte owRead() {
  byte value = 0;
  for (byte i = 0; i < 8; i++) {
    noInterrupts();
    owLow();
    delayMicroseconds(3);
    owRelease();
    delayMicroseconds(9);
    if (PIND & OW_BIT) value |= (1 << i);
    interrupts();
    delayMicroseconds(55);
  }
  return value;
}

byte owCrc(const byte *data, byte len) {
  byte crc = 0;
  while (len--) {
    byte b = *data++;
    for (byte i = 0; i < 8; i++) {
      bool mix = (crc ^ b) & 1;
      crc >>= 1;
      if (mix) crc ^= 0x8C;
      b >>= 1;
    }
  }
  return crc;
}

// temperature (C) dey; sensor na pele NAN
float readTemperature() {
  if (!owReset()) return NAN;
  owWrite(0xCC);            // ekta-i sensor
  owWrite(0x44);            // mapa shuru
  delay(750);

  if (!owReset()) return NAN;
  owWrite(0xCC);
  owWrite(0xBE);            // result porha
  byte d[9];
  for (byte i = 0; i < 9; i++) d[i] = owRead();

  if (d[4] == 0 || owCrc(d, 8) != d[8]) return NAN;
  return (int16_t)((d[1] << 8) | d[0]) / 16.0;
}

void setup() {
  Serial.begin(9600);
  esp.begin(9600);
}

// 30 ta reading niye majher man (noise bad dewar jonno)
float readVoltage(int pin) {
  const int N = 30;
  int a[N];
  analogRead(pin);                  // channel bodlanor por prothom reading bad
  for (int i = 0; i < N; i++) {
    int v = analogRead(pin);
    int j = i - 1;
    while (j >= 0 && a[j] > v) {    // sajiye rakha
      a[j + 1] = a[j];
      j--;
    }
    a[j + 1] = v;
    delay(20);
  }
  return ((a[N / 2 - 1] + a[N / 2]) / 2.0) * (5.0 / 1023.0);
}

float readTDS() {
  float voltage = readVoltage(TDS_PIN);
  float v = voltage / (1.0 + 0.02 * (waterTemp - 25.0));   // temperature compensation
  float tds = (133.42 * v * v * v - 255.86 * v * v + 857.39 * v) * 0.5;
  return tds * tdsFactor;
}

const char* turbidityStatus(float voltage) {
  float percent = voltage / clearVoltage * 100.0;
  if (voltage < 0.2)  return "Sensor check korun";
  if (percent >= 90)  return "Porishkar";
  if (percent >= 60)  return "Halka ghola";
  return "Onek ghola";
}

void printData(Stream &out, float temp, float turbidity, float tds, float phVoltage) {
  float ph = phRefValue + (phRefVoltage - phVoltage) / phSlope;  // voltage barle pH kome
  out.print("Temp: ");
  if (isnan(temp)) out.print("sensor nai");
  else { out.print(temp, 1); out.print(" C"); }
  out.print(" | Turbidity: ");
  out.print(turbidity, 2);
  out.print(" V (");
  out.print(turbidityStatus(turbidity));
  out.print(") | TDS: ");
  out.print(tds, 0);
  out.print(" ppm | pH: ");
  out.print(ph, 2);
  out.print(" (");
  out.print(phVoltage, 2);
  out.println(" V)");
}

void loop() {
  float temp = readTemperature();
  waterTemp = isnan(temp) ? 25.0 : temp;   // TDS er temperature compensation

  float turbidity = readVoltage(TURBIDITY_PIN);
  float tds = readTDS();

  float phVoltage = readVoltage(PH_PIN);

  printData(Serial, temp, turbidity, tds, phVoltage);  // Serial Monitor
  printData(esp, temp, turbidity, tds, phVoltage);     // ESP8266

  delay(1000);
}

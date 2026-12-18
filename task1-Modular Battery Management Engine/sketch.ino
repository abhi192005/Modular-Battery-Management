#define NUM_CELLS 4
const uint8_t CELL_PINS[NUM_CELLS] = {34, 35, 32, 33};
struct BmsData {
  float   voltage[NUM_CELLS];   // each cell, in volts
  uint8_t weakest, strongest;   // index of lowest / highest cell
  float   vMin, vMax, vAvg;
  float   imbalance;            // vMax - vMin
  float   soc;                  // State of Charge, 0..100 %
  float   threshold;            // adaptive limit (changes with SoC)
  int8_t  trend;                // +1 rising, 0 flat, -1 falling
  bool    imbalanceAlarm;       // imbalance > threshold
};
BmsData bms;
float readCellVoltage(uint8_t i) {
  int raw = analogRead(CELL_PINS[i]);      // 0..4095
  return 2.5f + (raw / 4095.0f) * 1.8f;    // maps to 2.5 V .. 4.3 V
}
void bmsUpdate() {
  float sum = 0;
  for (uint8_t i = 0; i < NUM_CELLS; i++) {
    bms.voltage[i] = readCellVoltage(i);
    sum += bms.voltage[i];
  }
  bms.vMin = bms.vMax = bms.voltage[0];
  bms.weakest = bms.strongest = 0;
  for (uint8_t i = 1; i < NUM_CELLS; i++) {
    if (bms.voltage[i] < bms.vMin) { bms.vMin = bms.voltage[i]; bms.weakest = i; }
    if (bms.voltage[i] > bms.vMax) { bms.vMax = bms.voltage[i]; bms.strongest = i; }
  }
  bms.vAvg      = sum / NUM_CELLS;
  bms.imbalance = bms.vMax - bms.vMin;
  bms.soc       = constrain((bms.vAvg - 3.0f) / 1.2f * 100.0f, 0.0f, 100.0f);
  bms.threshold = adaptiveThreshold(bms.soc);
  bms.imbalanceAlarm = bms.imbalance > bms.threshold;
  updateTrend();
}
float adaptiveThreshold(float soc) {
  if (soc >= 50) return 0.100f;   // healthy: allow 100 mV
  if (soc <= 20) return 0.050f;   // nearly empty: only 50 mV
  return 0.050f + (soc - 20) / 30.0f * 0.050f;   // slide between them
}
void updateTrend() {
  static uint32_t last = 0;
  static float ref = 0;
  if (millis() - last < 1000) return;        // check once per second
  last = millis();
  float d = bms.imbalance - ref;             // change since last check
  ref = bms.imbalance;
  bms.trend = d > 0.005f ? 1 : (d < -0.005f ? -1 : 0);
}
const BmsData& bmsGet() { return bms; }
void printReport() {
  const BmsData& b = bmsGet();
  const char* tr[] = {"FALLING", "FLAT", "RISING"};
  for (uint8_t i = 0; i < NUM_CELLS; i++) Serial.printf("C%d=%.3f ", i + 1, b.voltage[i]);
  Serial.printf("\nWeak=C%d Strong=C%d Imb=%.3f Thr=%.3f SoC=%.0f%% Trend=%s %s\n\n",
    b.weakest + 1, b.strongest + 1, b.imbalance, b.threshold, b.soc,
    tr[b.trend + 1], b.imbalanceAlarm ? "ALARM" : "OK");
}

void setup() { Serial.begin(115200); }

void loop() {
  static uint32_t t = 0;
  if (millis() - t >= 500) {      // runs every 500 ms
    t = millis();
    bmsUpdate();
    printReport();
  }
}

#include <Arduino.h>
#include <Wire.h>
#include <PCF8575Lite.h>

// ==== Chỉnh theo board của bạn ====
#ifndef SDA_PIN
#define SDA_PIN 38      // ESP32 DevKit thường: SDA=21
#endif
#ifndef SCL_PIN
#define SCL_PIN 39      // ESP32 DevKit thường: SCL=22
#endif

// ==== Địa chỉ thiết bị ====
PCF8575Lite pcfIn (0x24);  // PCF8575 số 1: Input
PCF8575Lite pcfOut(0x25);  // PCF8575 số 2: Output

// ==== Cấu hình đảo mức cho output ====
// Nếu LED đấu kiểu "VCC -> R -> LED -> Px", thì ghi LOW = LED bật.
// Khi muốn hiển thị LED "sáng khi input=1", bạn cần ĐẢO mức: output = ~input
// Đặt mask=0xFFFF để đảo toàn bộ; 0x0000 để không đảo. Bạn có thể chọn từng bit.
static const uint16_t OUTPUT_INVERT_MASK = 0x0000;  // đổi thành 0xFFFF nếu cần

// Cache để tránh ghi I2C không cần thiết
uint16_t lastIn  = 0xFFFF;
uint16_t lastOut = 0xFFFF;

void setup() {
  Serial.begin(115200);
  delay(200);

  // Khởi tạo I2C
  Wire.begin(SDA_PIN, SCL_PIN);

  // Khởi tạo 2 IC
  if (!pcfIn.begin())  { Serial.println("pcfIn (0x24) init FAILED");  while(1) delay(1000); }
  if (!pcfOut.begin()) { Serial.println("pcfOut (0x25) init FAILED"); while(1) delay(1000); }

  // Đặt toàn bộ 16 chân của IC input về INPUT (bit=1)
  for (uint8_t p = 0; p < 16; ++p) pcfIn.pinMode(p, INPUT);

  // Đặt toàn bộ 16 chân của IC output về OUTPUT
  for (uint8_t p = 0; p < 16; ++p) pcfOut.pinMode(p, OUTPUT);

  // Khởi tạo output ở trạng thái an toàn (tất cả HIGH = nhả)
  pcfOut.writePort(0xFFFF);
  lastOut = 0xFFFF;

  Serial.println("Ready: Mirroring 0x24 -> 0x25");
}

static inline uint16_t applyInvert(uint16_t v, uint16_t mask) {
  return (v & ~mask) | (~v & mask);
}

void loop() {
  // Đọc toàn bộ 16 kênh input (LOW byte trước, rồi HIGH)
  uint16_t valIn;
  if (!pcfIn.readPort(valIn)) {
    // Đọc lỗi: giữ nguyên output, in cảnh báo (không spam)
    static uint32_t lastWarn = 0;
    if (millis() - lastWarn > 1000) {
      lastWarn = millis();
      Serial.println("WARN: readPort(0x24) failed");
    }
    return;
  }

  // Chỉ in log khi có thay đổi input
  if (valIn != lastIn) {
    lastIn = valIn;
    Serial.printf("IN  (0x24): 0x%04X\r\n", valIn);
  }

  // Tính giá trị output sau khi áp đảo mức nếu cần
  uint16_t valOut = applyInvert(valIn, OUTPUT_INVERT_MASK);

  // Ghi ra output chỉ khi khác lần trước (giảm I2C traffic)
  if (valOut != lastOut) {
    if (pcfOut.writePort(valOut)) {
      lastOut = valOut;
      Serial.printf("OUT (0x25): 0x%04X\r\n", valOut);
    } else {
      Serial.println("ERROR: writePort(0x25) failed");
    }
  }

  // Chu kỳ quét — có thể giảm xuống 2–5ms nếu cần realtime hơn
  delay(20);
}

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// Pines I2C por defecto en DOIT ESP32 DEVKIT V1: SDA = GPIO21, SCL = GPIO22
#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
#define OLED_I2C_ADDR  0x3C

// Cambia a 'true' si quieres fondo blanco y trazos negros (estilo viñeta)
const bool INVERT_COLORS = false;

// Cambia a 'false' si quieres elegir tú la emoción por Monitor Serial (0 a 6)
bool autoCycleFaces = true;
const unsigned long FACE_DURATION_MS = 3200;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

enum SnoopyEmotion {
  EMOCION_COQUETO = 0,
  EMOCION_ENOJADO = 1,
  EMOCION_ASUSTADO = 2,
  EMOCION_TRISTE = 3,
  EMOCION_ENAMORADO = 4,
  EMOCION_ALEGRE = 5,
  EMOCION_DURMIENDO = 6,
  EMOCION_COUNT
};

const char* EMOTION_NAMES[EMOCION_COUNT] = {
  "COQUETO",
  "ENOJADO",
  "ASUSTADO",
  "TRISTE",
  "ENAMORADO",
  "ALEGRE",
  "DURMIENDO"
};

int currentEmotion = EMOCION_COQUETO;
unsigned long lastSwitchMs = 0;
unsigned long lastDrawMs = 0;

uint16_t fg() { return INVERT_COLORS ? SSD1306_BLACK : SSD1306_WHITE; }
uint16_t bg() { return INVERT_COLORS ? SSD1306_WHITE : SSD1306_BLACK; }

void fillOval(int cx, int cy, int rx, int ry, uint16_t color) {
  for (int y = -ry; y <= ry; y++) {
    float normY = (float)y / (float)ry;
    float spanX = sqrtf(fmaxf(0.0f, 1.0f - normY * normY)) * rx;
    int x1 = cx - (int)roundf(spanX);
    int x2 = cx + (int)roundf(spanX);
    display.drawFastHLine(x1, cy + y, x2 - x1 + 1, color);
  }
}

void drawHeart(int cx, int cy, int size, uint16_t color) {
  // Corazón compacto y limpio para el estado ENAMORADO
  int r = max(2, size / 3);
  fillOval(cx - r, cy - r / 2, r, r, color);
  fillOval(cx + r, cy - r / 2, r, r, color);
  display.fillTriangle(
    cx - r * 2, cy - r / 3,
    cx + r * 2, cy - r / 3,
    cx, cy + size,
    color
  );
}

void drawCurveArc(int cx, int cy, int rx, int ry, int startDeg, int endDeg, int thick = 2) {
  uint16_t c = fg();
  int step = (endDeg >= startDeg) ? 8 : -8;

  for (int t = 0; t < thick; t++) {
    bool hasPrev = false;
    int px = 0, py = 0;
    for (int deg = startDeg; (step > 0) ? (deg <= endDeg) : (deg >= endDeg); deg += step) {
      float rad = deg * 0.01745329f;
      int x = cx + (int)roundf(cosf(rad) * rx);
      int y = cy - (int)roundf(sinf(rad) * ry) + t;
      if (hasPrev) {
        display.drawLine(px, py, x, y, c);
      }
      px = x;
      py = y;
      hasPrev = true;
    }
  }
}

void drawThickLine(int x0, int y0, int x1, int y1, int thick = 2) {
  uint16_t c = fg();
  for (int i = 0; i < thick; i++) {
    display.drawLine(x0, y0 + i, x1, y1 + i, c);
  }
}

void setSnoobyEmotion(SnoopyEmotion emotion, bool lockManual = true) {
  currentEmotion = (int)emotion;
  if (lockManual) {
    autoCycleFaces = false;
  }
  lastSwitchMs = millis();
  Serial.print("Emocion activa: ");
  Serial.print(currentEmotion);
  Serial.print(" - ");
  Serial.println(EMOTION_NAMES[currentEmotion]);
}

void drawSnoobyEmotion(int emotionId, int dx, int dy, unsigned long now) {
  uint16_t c = fg();

  switch (emotionId) {
    case EMOCION_COQUETO: {
      // Trazo alto, ojo ovalado a la derecha y líneas inclinadas a la izquierda
      drawThickLine(64 + dx, 8 + dy, 62 + dx, 24 + dy, 3);
      drawCurveArc(58 + dx, 12 + dy, 12, 6, 130, 35, 2);

      fillOval(76 + dx, 36 + dy, 7, 10, c);
      drawCurveArc(76 + dx, 33 + dy, 9, 8, 125, 10, 2);

      drawThickLine(36 + dx, 31 + dy, 54 + dx, 37 + dy, 3);
      drawThickLine(38 + dx, 45 + dy, 56 + dx, 38 + dy, 3);
      drawThickLine(48 + dx, 55 + dy, 57 + dx, 40 + dy, 3);
      break;
    }

    case EMOCION_ENOJADO: {
      int jitter = ((now / 110) % 2 == 0) ? 0 : 1;
      // Ceja arqueada alta, ojo ovalado con arco inferior y trazo izquierdo
      drawCurveArc(74 + dx, 16 + dy + jitter, 20, 12, 165, 10, 3);
      drawCurveArc(74 + dx, 35 + dy, 12, 14, 150, -30, 2);
      fillOval(77 + dx, 37 + dy, 6, 8, c);
      drawCurveArc(75 + dx, 48 + dy, 14, 7, 200, 345, 2);

      drawCurveArc(44 + dx, 30 + dy, 10, 8, 170, 20, 2);
      drawThickLine(38 + dx, 26 + dy, 43 + dx, 35 + dy, 2);
      drawThickLine(48 + dx, 25 + dy, 46 + dx, 34 + dy, 2);
      break;
    }

    case EMOCION_ASUSTADO: {
      int pulse = ((now / 120) % 2 == 0) ? -1 : 1;
      // Cejas abiertas arriba, dos óvalos centrados, curvas de contorno y rayitas laterales
      drawThickLine(44 + dx, 22 + dy + pulse, 58 + dx, 10 + dy + pulse, 3);
      drawThickLine(68 + dx, 10 + dy + pulse, 86 + dx, 21 + dy + pulse, 3);

      drawCurveArc(46 + dx, 35 + dy, 16, 15, 115, 250, 2);
      drawCurveArc(80 + dx, 35 + dy, 18, 16, -50, 115, 2);

      fillOval(50 + dx, 39 + dy, 6, 7, c);
      fillOval(72 + dx, 39 + dy, 6, 8, c);

      drawCurveArc(22 + dx, 38 + dy, 7, 11, 140, 225, 2);
      drawCurveArc(106 + dx, 38 + dy, 7, 11, -45, 40, 2);
      break;
    }

    case EMOCION_TRISTE: {
      // Cejas caídas al centro, óvalos pequeños y curvas laterales
      drawCurveArc(54 + dx, 16 + dy, 14, 8, 155, 45, 3);
      drawCurveArc(76 + dx, 16 + dy, 14, 8, 135, 25, 3);

      fillOval(48 + dx, 40 + dy, 6, 7, c);
      fillOval(76 + dx, 40 + dy, 6, 7, c);

      drawCurveArc(24 + dx, 38 + dy, 8, 12, 140, 220, 3);
      drawCurveArc(104 + dx, 38 + dy, 8, 12, -40, 40, 3);
      break;
    }

    case EMOCION_ENAMORADO: {
      int beat = (int)roundf(sinf(now / 190.0f) * 1.5f);
      // Cejas finas arriba, arcos envolventes, dos corazones y rayitas laterales
      drawCurveArc(48 + dx, 14 + dy, 12, 4, 165, 25, 2);
      drawCurveArc(78 + dx, 14 + dy, 12, 4, 155, 15, 2);

      drawCurveArc(44 + dx, 34 + dy, 18, 17, 115, 245, 2);
      drawCurveArc(82 + dx, 34 + dy, 20, 18, -55, 120, 2);

      drawHeart(50 + dx, 37 + dy + beat, 8, c);
      drawHeart(76 + dx, 38 + dy + beat, 8, c);

      drawCurveArc(20 + dx, 36 + dy, 7, 11, 140, 220, 2);
      drawCurveArc(108 + dx, 38 + dy, 7, 11, -40, 40, 2);
      break;
    }

    case EMOCION_ALEGRE: {
      int bounce = (int)roundf(fabsf(sinf(now / 210.0f)) * -2.5f);
      // Cejas curvas arriba y dos arcos con óvalos marcados
      drawCurveArc(44 + dx, 15 + dy + bounce, 10, 5, 165, 25, 3);
      drawCurveArc(78 + dx, 14 + dy + bounce, 12, 5, 165, 20, 3);

      drawCurveArc(42 + dx, 34 + dy + bounce, 14, 13, 175, 10, 3);
      fillOval(47 + dx, 39 + dy + bounce, 7, 8, c);

      drawCurveArc(78 + dx, 34 + dy + bounce, 15, 14, 175, 10, 3);
      fillOval(83 + dx, 40 + dy + bounce, 7, 9, c);
      break;
    }

    case EMOCION_DURMIENDO:
    default: {
      // Trazo superior, z inclinada arriba y ojos cerrados horizontales
      drawCurveArc(52 + dx, 20 + dy, 8, 4, 160, 30, 2);

      drawThickLine(62 + dx, 9 + dy, 74 + dx, 12 + dy, 2);
      drawThickLine(74 + dx, 12 + dy, 63 + dx, 22 + dy, 2);
      drawThickLine(63 + dx, 22 + dy, 78 + dx, 24 + dy, 2);

      drawCurveArc(46 + dx, 39 + dy, 14, 3, 195, 345, 3);
      drawCurveArc(82 + dx, 39 + dy, 15, 3, 195, 345, 3);
      break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(400);

  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    Serial.println("No se encontro la OLED en 0x3C. Revisa SDA=21, SCL=22 o direccion 0x3D.");
  }

  Serial.println("=== Prueba de 7 emociones de Snoobyto (sin Gemini) ===");
  Serial.println("0: COQUETO | 1: ENOJADO | 2: ASUSTADO | 3: TRISTE");
  Serial.println("4: ENAMORADO | 5: ALEGRE | 6: DURMIENDO | 'a': ciclo automatico");
  lastSwitchMs = millis();
}

void loop() {
  unsigned long now = millis();

  while (Serial.available() > 0) {
    char ch = (char)Serial.read();
    if (ch >= '0' && ch <= '6') {
      setSnoobyEmotion((SnoopyEmotion)(ch - '0'), true);
    } else if (ch == 'a' || ch == 'A') {
      autoCycleFaces = true;
      lastSwitchMs = now;
      Serial.println("Ciclo automatico activado.");
    }
  }

  if (autoCycleFaces && (now - lastSwitchMs >= FACE_DURATION_MS)) {
    lastSwitchMs = now;
    currentEmotion = (currentEmotion + 1) % EMOCION_COUNT;
  }

  if (now - lastDrawMs >= 65) {
    lastDrawMs = now;

    // Movimiento continuo sutil para que nunca quede estática
    int dx = (int)roundf(sinf(now / 520.0f) * 2.0f);
    int dy = (int)roundf(cosf(now / 380.0f) * 1.5f);

    display.fillScreen(bg());
    drawSnoobyEmotion(currentEmotion, dx, dy, now);
    display.display();
  }
}
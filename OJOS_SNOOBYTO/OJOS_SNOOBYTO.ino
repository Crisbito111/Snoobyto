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

// Cambia a 'false' si quieres elegir tú la cara por Monitor Serial (0 a 5)
bool autoCycleFaces = true;
const unsigned long FACE_DURATION_MS = 3200;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

enum SnoopyFace {
  FACE_CURIOUS_BROW = 0, // cara 0: ceja derecha alta, ojos inclinados
  FACE_UNDER_ARCH   = 1, // cara 1: arcos altos con ojos pegados debajo
  FACE_SOFT_CHEEKS  = 2, // cara 2: ojos centrados con curvas laterales
  FACE_SMILE_LINES  = 3, // cara 3: contorno, ojos y mejillas
  FACE_SIDE_PEEK    = 4, // cara 4: gesto ladeado / de reojo
  FACE_LOW_ANGLE    = 5, // cara 5: vista baja con borde superior y ojos pequeños
  FACE_COUNT
};

int currentFace = FACE_CURIOUS_BROW;
unsigned long lastFaceSwitchMs = 0;
unsigned long lastDrawMs = 0;

uint16_t fg() { return INVERT_COLORS ? SSD1306_BLACK : SSD1306_WHITE; }
uint16_t bg() { return INVERT_COLORS ? SSD1306_WHITE : SSD1306_BLACK; }

// Dibuja un óvalo relleno
void fillOval(int cx, int cy, int rx, int ry, uint16_t color) {
  for (int y = -ry; y <= ry; y++) {
    float normY = (float)y / (float)ry;
    float spanX = sqrtf(fmaxf(0.0f, 1.0f - normY * normY)) * rx;
    int x1 = cx - (int)roundf(spanX);
    int x2 = cx + (int)roundf(spanX);
    display.drawFastHLine(x1, cy + y, x2 - x1 + 1, color);
  }
}

// Dibuja un trazo curvo grueso entre dos ángulos (0° = derecha, 90° = arriba, 180° = izquierda, 270° = abajo)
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

void drawSnoopyFace(int faceId, int dx, int dy) {
  uint16_t c = fg();

  switch (faceId) {
    case FACE_CURIOUS_BROW: {
      // Cejas y ojos expandidos horizontalmente para aprovechar más ancho
      drawCurveArc(30 + dx, 17 + dy, 16, 6, 165, 25, 2);
      drawCurveArc(92 + dx, 15 + dy, 20, 10, 155, -25, 2);

      fillOval(36 + dx, 38 + dy, 9, 10, c);
      fillOval(78 + dx, 39 + dy, 9, 11, c);
      break;
    }

    case FACE_UNDER_ARCH: {
      // Arcos anchos con ojos ubicados debajo
      drawCurveArc(34 + dx, 24 + dy, 16, 11, 175, 5, 2);
      drawCurveArc(84 + dx, 22 + dy, 18, 13, 175, 5, 2);

      fillOval(40 + dx, 31 + dy, 8, 8, c);
      fillOval(90 + dx, 33 + dy, 8, 9, c);
      break;
    }

    case FACE_SOFT_CHEEKS: {
      // Cejas amplias, curvas laterales cerca de los bordes y ojos más espaciados
      drawCurveArc(34 + dx, 14 + dy, 22, 7, 170, 35, 2);
      drawCurveArc(94 + dx, 14 + dy, 22, 7, 145, 10, 2);

      drawCurveArc(14 + dx, 34 + dy, 10, 14, 130, 220, 2);
      drawCurveArc(114 + dx, 34 + dy, 10, 14, -40, 50, 2);

      fillOval(44 + dx, 35 + dy, 8, 9, c);
      fillOval(84 + dx, 35 + dy, 8, 9, c);
      break;
    }

    case FACE_SMILE_LINES: {
      // Contorno superior más ancho, ojos con mayor separación y mejillas cerca de los lados
      drawCurveArc(64 + dx, 32 + dy, 52, 25, 158, 22, 2);
      drawCurveArc(44 + dx, 33 + dy, 20, 16, 165, 65, 2);
      drawCurveArc(78 + dx, 34 + dy, 22, 18, 135, 15, 2);

      fillOval(46 + dx, 38 + dy, 7, 8, c);
      fillOval(76 + dx, 39 + dy, 7, 9, c);

      drawCurveArc(16 + dx, 37 + dy, 6, 10, 135, 225, 2);
      drawCurveArc(112 + dx, 37 + dy, 6, 10, -45, 45, 2);
      break;
    }

    case FACE_SIDE_PEEK: {
      // Gestos más amplios a izquierda y derecha
      drawCurveArc(34 + dx, 34 + dy, 18, 7, 150, 35, 2);
      drawCurveArc(32 + dx, 44 + dy, 16, 6, 160, 30, 2);

      fillOval(82 + dx, 34 + dy, 8, 10, c);
      drawCurveArc(88 + dx, 25 + dy, 22, 13, 140, 25, 2);
      break;
    }

    case FACE_LOW_ANGLE:
    default: {
      // Borde superior ancho y ojos más separados
      drawCurveArc(64 + dx, 25 + dy, 56, 13, 185, -5, 3);
      drawCurveArc(16 + dx, 36 + dy, 10, 13, 135, 225, 2);
      drawCurveArc(112 + dx, 34 + dy, 10, 11, -35, 45, 2);

      fillOval(44 + dx, 41 + dy, 8, 8, c);
      fillOval(80 + dx, 39 + dy, 8, 9, c);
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

  Serial.println("=== Prueba de caras Snoopy (sin Gemini) ===");
  Serial.println("Envia 0..5 para fijar una cara, o 'a' para ciclo automatico.");
  lastFaceSwitchMs = millis();
}

void loop() {
  unsigned long now = millis();

  while (Serial.available() > 0) {
    char ch = (char)Serial.read();
    if (ch >= '0' && ch <= '5') {
      currentFace = ch - '0';
      autoCycleFaces = false;
      Serial.print("Mostrando cara #");
      Serial.println(currentFace);
    } else if (ch == 'a' || ch == 'A') {
      autoCycleFaces = true;
      lastFaceSwitchMs = now;
      Serial.println("Ciclo automatico activado.");
    }
  }

  if (autoCycleFaces && (now - lastFaceSwitchMs >= FACE_DURATION_MS)) {
    lastFaceSwitchMs = now;
    currentFace = (currentFace + 1) % FACE_COUNT;
  }

  if (now - lastDrawMs >= 65) {
    lastDrawMs = now;

    // Movimiento continuo sutil para que nunca quede congelada
    int dx = (int)roundf(sinf(now / 520.0f) * 2.0f);
    int dy = (int)roundf(cosf(now / 380.0f) * 1.5f);

    display.fillScreen(bg());
    drawSnoopyFace(currentFace, dx, dy);
    display.display();
  }
}
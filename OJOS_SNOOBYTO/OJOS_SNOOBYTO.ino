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
  FACE_CURIOUS_BROW = 0, // img 1: ceja derecha alta, ojos inclinados
  FACE_UNDER_ARCH   = 1, // img 2: arcos altos con ojos pegados debajo
  FACE_SOFT_CHEEKS  = 2, // img 3: ojos pequeños centrados con curvas laterales
  FACE_SMILE_LINES  = 3, // img 4: ojos ligeramente inclinados + líneas expresivas
  FACE_SIDE_PEEK    = 4, // img 5: gesto ladeado / de reojo
  FACE_LOW_ANGLE    = 5, // img 6: vista baja bajo la ceja/borde con ojos pequeños
  FACE_COUNT
};

int currentFace = FACE_CURIOUS_BROW;
unsigned long lastFaceSwitchMs = 0;
unsigned long lastDrawMs = 0;

uint16_t fg() { return INVERT_COLORS ? SSD1306_BLACK : SSD1306_WHITE; }
uint16_t bg() { return INVERT_COLORS ? SSD1306_WHITE : SSD1306_BLACK; }

// Dibuja un óvalo relleno (aproximado con polígonos/elipse)
void fillOval(int cx, int cy, int rx, int ry, uint16_t color) {
  for (int y = -ry; y <= ry; y++) {
    float normY = (float)y / (float)ry;
    float spanX = sqrtf(fmaxf(0.0f, 1.0f - normY * normY)) * rx;
    int x1 = cx - (int)roundf(spanX);
    int x2 = cx + (int)roundf(spanX);
    display.drawFastHLine(x1, cy + y, x2 - x1 + 1, color);
  }
}

// Dibuja un trazo curvo grueso entre dos ángulos (en grados)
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
      // Ceja izquierda corta y suave; ceja derecha más alta y curvada hacia abajo
      drawCurveArc(42 + dx, 18 + dy, 9, 5, 165, 25, 2);
      drawCurveArc(84 + dx, 16 + dy, 12, 9, 155, -25, 2);

      // Dos óvalos ligeramente inclinados
      fillOval(45 + dx, 38 + dy, 6, 8, c);
      fillOval(72 + dx, 39 + dy, 6, 9, c);
      break;
    }

    case FACE_UNDER_ARCH: {
      // Dos arcos pronunciados con los ojos ubicados justo debajo
      drawCurveArc(46 + dx, 24 + dy, 9, 10, 175, 5, 2);
      drawCurveArc(76 + dx, 22 + dy, 10, 12, 175, 5, 2);

      fillOval(50 + dx, 31 + dy, 5, 6, c);
      fillOval(81 + dx, 33 + dy, 5, 7, c);
      break;
    }

    case FACE_SOFT_CHEEKS: {
      // Cejas superiores arqueadas + curvas laterales + óvalos pequeños
      drawCurveArc(45 + dx, 14 + dy, 14, 6, 170, 35, 2);
      drawCurveArc(83 + dx, 14 + dy, 14, 6, 145, 10, 2);

      drawCurveArc(30 + dx, 34 + dy, 8, 12, 130, 220, 2);
      drawCurveArc(98 + dx, 34 + dy, 8, 12, -40, 50, 2);

      fillOval(52 + dx, 35 + dy, 5, 7, c);
      fillOval(76 + dx, 35 + dy, 5, 7, c);
      break;
    }

    case FACE_SMILE_LINES: {
      // Ojos un poco inclinados hacia adentro + líneas expresivas alrededor
      drawCurveArc(44 + dx, 28 + dy, 12, 13, 125, 225, 2);
      drawCurveArc(86 + dx, 24 + dy, 14, 14, 150, -35, 2);

      fillOval(56 + dx, 32 + dy, 5, 7, c);
      fillOval(72 + dx, 31 + dy, 5, 8, c);

      // Pequeñas curvas abajo/afuera
      drawCurveArc(48 + dx, 46 + dy, 7, 4, 210, 320, 2);
      drawCurveArc(76 + dx, 46 + dy, 8, 5, 210, 330, 2);
      break;
    }

    case FACE_SIDE_PEEK: {
      // Expresión ladeada / de reojo
      drawCurveArc(46 + dx, 34 + dy, 10, 6, 150, 35, 2);
      drawCurveArc(44 + dx, 43 + dy, 9, 5, 160, 30, 2);

      fillOval(72 + dx, 34 + dy, 5, 8, c);
      drawCurveArc(76 + dx, 26 + dy, 14, 12, 140, 25, 2);
      break;
    }

    case FACE_LOW_ANGLE:
    default: {
      // Vista baja con borde/ceja superior y dos óvalos pequeños
      drawCurveArc(64 + dx, 26 + dy, 38, 12, 185, -5, 3);
      drawCurveArc(36 + dx, 36 + dy, 8, 11, 135, 225, 2);
      drawCurveArc(88 + dx, 34 + dy, 7, 9, -35, 45, 2);

      fillOval(52 + dx, 41 + dy, 5, 6, c);
      fillOval(72 + dx, 39 + dy, 5, 7, c);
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

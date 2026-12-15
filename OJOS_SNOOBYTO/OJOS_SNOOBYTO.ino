#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>

// Pines I2C por defecto en DOIT ESP32 DEVKIT V1: SDA = GPIO21, SCL = GPIO22
#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  64
#define OLED_RESET     -1
#define OLED_I2C_ADDR  0x3C

// 'true' = fondo blanco y trazos negros (estilo viñeta)
const bool INVERT_COLORS = false;

// 'false' = eliges la emoción por Monitor Serial (0 a 6), 'a' vuelve al ciclo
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
  "COQUETO", "ENOJADO", "ASUSTADO", "TRISTE", "ENAMORADO", "ALEGRE", "DURMIENDO"
};

int currentEmotion = EMOCION_COQUETO;
unsigned long lastSwitchMs = 0;
unsigned long lastDrawMs = 0;

uint16_t fg() { return INVERT_COLORS ? SSD1306_BLACK : SSD1306_WHITE; }
uint16_t bg() { return INVERT_COLORS ? SSD1306_WHITE : SSD1306_BLACK; }

// ---------------------------------------------------------------
// Herramientas de dibujo
// ---------------------------------------------------------------

void fillOval(int cx, int cy, int rx, int ry, uint16_t color) {
  for (int y = -ry; y <= ry; y++) {
    float normY = (float)y / (float)ry;
    float spanX = sqrtf(fmaxf(0.0f, 1.0f - normY * normY)) * rx;
    int x1 = cx - (int)roundf(spanX);
    int x2 = cx + (int)roundf(spanX);
    display.drawFastHLine(x1, cy + y, x2 - x1 + 1, color);
  }
}

// PINCEL: curva de Bezier cuadratica (inicio, control, fin) con grosor
// que cambia de r0 a r1 -> da el trazo afilado de tinta de los recortes.
void brush(float x0, float y0, float cx, float cy, float x1, float y1,
           float r0, float r1, uint16_t color) {
  float len = sqrtf((cx - x0) * (cx - x0) + (cy - y0) * (cy - y0)) + sqrtf((x1 - cx) * (x1 - cx) + (y1 - cy) * (y1 - cy));
  int n = max(26, (int)(len * 2.0f));
  for (int i = 0; i <= n; i++) {
    float t = (float)i / n;
    float u = 1.0f - t;
    int x = (int)roundf(u * u * x0 + 2 * u * t * cx + t * t * x1);
    int y = (int)roundf(u * u * y0 + 2 * u * t * cy + t * t * y1);
    int r = (int)roundf(r0 + (r1 - r0) * t);
    if (r <= 0) display.drawPixel(x, y, color);
    else display.fillCircle(x, y, r, color);
  }
}

void drawHeart(int cx, int cy, int size, uint16_t color) {
  int r = max(3, size / 3);
  int topY = cy - r / 2;

  display.fillCircle(cx - r + 1, topY, r, color);
  display.fillCircle(cx + r - 1, topY, r, color);

  int leftX  = cx - (r * 2) + 1;
  int rightX = cx + (r * 2) - 1;
  int tipY   = cy + r * 2 + 1;

  display.fillTriangle(leftX, topY + 1, rightX, topY + 1, cx, tipY, color);

  if (size >= 9) {
    display.fillTriangle(cx - 2, topY - r, cx + 2, topY - r, cx, topY, bg());
  }
}

void drawCurveArc(int cx, int cy, int rx, int ry, int startDeg, int endDeg, int thick = 2) {
  uint16_t c = fg();
  int step = (endDeg >= startDeg) ? 6 : -6;

  for (int t = 0; t < thick; t++) {
    bool hasPrev = false;
    int px = 0, py = 0;
    for (int deg = startDeg; (step > 0) ? (deg <= endDeg) : (deg >= endDeg); deg += step) {
      float rad = deg * 0.01745329f;
      int x = cx + (int)roundf(cosf(rad) * rx);
      int y = cy - (int)roundf(sinf(rad) * ry) + t;
      if (hasPrev) display.drawLine(px, py, x, y, c);
      px = x;
      py = y;
      hasPrev = true;
    }
  }
}

void drawThickLine(int x0, int y0, int x1, int y1, int thick = 3) {
  uint16_t c = fg();
  for (int i = 0; i < thick; i++) {
    display.drawLine(x0, y0 + i, x1, y1 + i, c);
  }
}

// Z pequena para el sueno
void drawZ(int x, int y, int s, uint16_t c) {
  display.drawLine(x, y, x + s, y, c);
  display.drawLine(x + s, y, x, y + s, c);
  display.drawLine(x, y + s, x + s, y + s, c);
  if (s >= 6) {
    display.drawLine(x, y + 1, x + s, y + 1, c);
    display.drawLine(x + s, y + 1, x, y + s + 1, c);
    display.drawLine(x, y + s + 1, x + s, y + s + 1, c);
  }
}

// Ojo en arco "n" del recorte ALEGRE (arco grueso con hueco abajo)
void drawArchEye(int cx, int cy, int rx, int ry, uint16_t c) {
  fillOval(cx, cy, rx, ry, c);
  fillOval(cx - 1, cy + 2, rx - 4, ry - 4, bg());          // hueco interior
  display.fillRect(cx - rx + 4, cy + 3, rx - 2, ry + 2, bg()); // abre la parte baja
}

// ---- Dibujo en coordenadas del RECORTE original ----
// setMap(escala, cx, cy): el punto (cx,cy) del recorte queda en el centro de la OLED.
float mapS = 1.0f, mapOX = 0.0f, mapOY = 0.0f;
void setMap(float sc, float cx, float cy) { mapS = sc; mapOX = 64.0f - cx * sc; mapOY = 32.0f - cy * sc; }
float MX(float x) { return mapOX + x * mapS; }
float MY(float y) { return mapOY + y * mapS; }
void cb(float x0, float y0, float cx, float cy, float x1, float y1, float r0, float r1) {
  brush(MX(x0), MY(y0), MX(cx), MY(cy), MX(x1), MY(y1), r0 * mapS, r1 * mapS, fg());
}
void co(float x, float y, float rx, float ry) {
  fillOval((int)roundf(MX(x)), (int)roundf(MY(y)), (int)roundf(rx * mapS), (int)roundf(ry * mapS), fg());
}
void cc(float x, float y, float r) {
  display.fillCircle((int)roundf(MX(x)), (int)roundf(MY(y)), (int)roundf(r * mapS), fg());
}

void setSnoobyEmotion(SnoopyEmotion emotion, bool lockManual = true) {
  currentEmotion = (int)emotion;
  if (lockManual) autoCycleFaces = false;
  lastSwitchMs = millis();
  Serial.print("Emocion activa: ");
  Serial.print(currentEmotion);
  Serial.print(" - ");
  Serial.println(EMOTION_NAMES[currentEmotion]);
}

// ---------------------------------------------------------------
// Caras
// ---------------------------------------------------------------

void drawSnoobyEmotion(int emotionId, int dx, int dy, unsigned long now) {
  uint16_t c = fg();

  switch (emotionId) {

    // ---- COQUETO: ceja con banderita, ojo en coma y 3 pestanas (recorte original) ----
    case EMOCION_COQUETO: {
      setMap(0.36f, 122, 110);
      int lift = (int)roundf(sinf(now / 260.0f) * 5.0f);   // ceja sube y baja
      int fl   = (int)roundf(sinf(now / 170.0f) * 5.0f);   // pestanas aletean

      // Ceja gruesa inclinada + banderita arriba
      cb(137, 37 + lift, 134, 50 + lift, 123, 72 + lift, 6, 4);
      cb(126, 36 + lift, 138, 34 + lift, 152, 34 + lift, 3, 3);

      // Ojo en coma: punta fina arriba, bola abajo
      cb(172, 97, 148, 100, 156, 128, 1, 8);
      cc(156, 124, 8);

      // Tres pestanas: gruesas a la izquierda, convergen a la derecha
      cb(72, 125 + fl, 100, 122, 128, 152, 7, 0);
      cb(80, 162 + fl, 105, 148, 128, 152, 7, 0);
      cb(90, 182 + fl, 104, 165, 128, 152, 7, 0);
      break;
    }

    // ---- ENOJADO: ojo copiado del Snoopy de perfil (ceja en S, ojo de costado, parpados) ----
    case EMOCION_ENOJADO: {
      setMap(0.11f, 300, 300);                                    // coordenadas de la referencia
      int look = (int)roundf(sinf(now / 520.0f) * 10.0f);         // pupila se mueve apenas
      int lift = (int)roundf(sinf(now / 300.0f) * 14.0f);         // ceja sube/baja apenas

      // Pelitos de la ceja (izquierda)
      cb(0, 350, 70, 320, 140, 300, 0, 0);
      cb(0, 354, 70, 324, 140, 304, 0, 0);
      cb(40, 210, 90, 200, 135, 235, 0, 0);
      co(130, 372, 20, 32);                                       // mancha oscura
      cb(190, 305, 198, 250, 225, 210, 0, 0);

      // Ceja en forma de S (se dibuja dos veces para que sea mas gruesa)
      for (int k = 0; k < 2; k++) {
        int o = k * 10 + lift;
        cb(200, 335 + o, 300, 345 + o, 400, 210 + o, 0, 0);
        cb(400, 210 + o, 450, 130 + o, 520, 70 + o, 0, 0);
        cb(520, 70 + o, 580, 50 + o, 595, 100 + o, 0, 0);
        cb(595, 100 + o, 598, 115 + o, 592, 132 + o, 0, 0);
      }

      // Contorno derecho del ojo y pupila negra
      cb(435, 195, 505, 270, 490, 380, 0, 0);
      cb(490, 380, 486, 450, 445, 492, 0, 0);
      co(447 + look, 382, 40, 75);

      // Parpado inferior y arco de abajo
      cb(298, 432, 320, 520, 420, 525, 1, 0);
      cb(420, 525, 450, 520, 470, 492, 0, 0);
      cb(350, 572, 460, 592, 540, 490, 1, 0);
      break;
    }

    // ---- ASUSTADO (aprobada, sin cambios) ----
    case EMOCION_ASUSTADO: {
      int pulse = ((now / 120) % 2 == 0) ? -1 : 1;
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

    // ---- TRISTE: cejas "/ \", dos ovalitos y parentesis laterales ----
    case EMOCION_TRISTE: {
      // parpadeo lento
      bool blink = ((now / 100) % 40) < 2;
      int sag = (int)roundf(sinf(now / 700.0f) * 1.0f);

      // Cejas gruesas arriba (extremo interior alto -> cara triste)
      brush(39 + dx, 28 + dy + sag, 46 + dx, 21 + dy + sag, 57 + dx, 11 + dy + sag, 1, 3, c);
      brush(71 + dx, 11 + dy + sag, 82 + dx, 21 + dy + sag, 89 + dx, 28 + dy + sag, 3, 1, c);

      // Ojitos ovalados
      if (blink) {
        display.fillRect(46 + dx, 43 + dy, 9, 2, c);
        display.fillRect(74 + dx, 43 + dy, 9, 2, c);
      } else {
        fillOval(50 + dx, 43 + dy, 3, 6, c);
        fillOval(78 + dx, 43 + dy, 3, 6, c);
      }

      // Parentesis laterales
      brush(37 + dx, 34 + dy, 30 + dx, 44 + dy, 38 + dx, 55 + dy, 1, 1, c);
      brush(91 + dx, 34 + dy, 98 + dx, 44 + dy, 90 + dx, 55 + dy, 1, 1, c);
      break;
    }

    // ---- ENAMORADO: todo quieto, solo los corazones laten (se agrandan y achican) ----
    case EMOCION_ENAMORADO: {
      int heartSize = 16 + (int)roundf(sinf(now / 190.0f) * 3.0f);   // 13..19 -> latido

      // Cejas
      drawCurveArc(46, 13, 13, 4, 165, 25, 2);
      drawCurveArc(82, 13, 13, 4, 155, 15, 2);

      // Contornos de los ojos
      drawCurveArc(40, 34, 18, 17, 115, 245, 2);
      drawCurveArc(88, 34, 20, 18, -55, 120, 2);

      // Corazones grandes que laten
      drawHeart(47, 36, heartSize, c);
      drawHeart(81, 36, heartSize, c);

      // Curvas laterales
      drawCurveArc(16, 36, 7, 11, 140, 220, 2);
      drawCurveArc(112, 38, 7, 11, -40, 40, 2);
      break;
    }

    // ---- ALEGRE: cejitas arriba y dos ojos en arco "n" ----
    case EMOCION_ALEGRE: {
      int bounce = (int)roundf(fabsf(sinf(now / 210.0f)) * -3.0f);

      // Ceja izquierda corta y caida, ceja derecha mas gruesa y arqueada
      brush(40 + dx, 12 + dy + bounce, 47 + dx, 12 + dy + bounce, 52 + dx, 19 + dy + bounce, 1, 3, c);
      brush(70 + dx, 15 + dy + bounce, 80 + dx, 6 + dy + bounce, 90 + dx, 15 + dy + bounce, 1, 3, c);

      // Ojos: arcos gruesos con hueco
      drawArchEye(46 + dx, 40 + dy + bounce, 10, 12, c);
      drawArchEye(80 + dx, 40 + dy + bounce, 10, 12, c);
      // pupila negra en la parte derecha-baja de cada arco
      fillOval(50 + dx, 45 + dy + bounce, 3, 5, c);
      fillOval(84 + dx, 45 + dy + bounce, 3, 5, c);
      break;
    }

    // ---- DURMIENDO: arco y marquita arriba, dos ojos cerrados y Z flotando ----
    case EMOCION_DURMIENDO:
    default: {
      int breath = (int)roundf(sinf(now / 700.0f) * 1.0f);

      // Arco fino arriba a la izquierda y marquita arriba a la derecha
      brush(40 + dx, 24 + dy, 47 + dx, 15 + dy, 58 + dx, 22 + dy, 1, 1, c);
      brush(78 + dx, 17 + dy, 82 + dx, 14 + dy, 87 + dx, 16 + dy, 1, 0, c);

      // Ojos cerrados: trazos gruesos con ligera caida
      brush(36 + dx, 40 + dy + breath, 46 + dx, 45 + dy + breath, 58 + dx, 40 + dy + breath, 1, 3, c);
      brush(70 + dx, 40 + dy + breath, 82 + dx, 45 + dy + breath, 93 + dx, 41 + dy + breath, 3, 1, c);

      // Z que suben y crecen (3 fases desfasadas)
      for (int k = 0; k < 3; k++) {
        float ph = fmodf(now / 2400.0f + k / 3.0f, 1.0f);
        int zx = 98 + (int)(ph * 12);
        int zy = 30 - (int)(ph * 24);
        int zs = 3 + (int)(ph * 6);
        if (zy > 0) drawZ(zx, zy, zs, c);
      }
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

  Serial.println("=== Snoobyto: 7 emociones ===");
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

    // Deriva suave de toda la cara (solo en las caras que usan dx/dy)
    int dx = (int)roundf(sinf(now / 520.0f) * 2.0f);
    int dy = (int)roundf(cosf(now / 380.0f) * 1.5f);

    display.fillScreen(bg());
    drawSnoobyEmotion(currentEmotion, dx, dy, now);
    display.display();
  }
}

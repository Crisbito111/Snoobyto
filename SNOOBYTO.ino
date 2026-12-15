#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// =========================================================================
// 1. ZONA DE CONFIGURACION
// =========================================================================

// Red Wi-Fi (solo 2.4 GHz en ESP32)
const char* WIFI_SSID      = "Cris111";
const char* WIFI_PASSWORD  = "mae123456";

// Tu API Key de Google AI Studio (recuerda rotarla luego si la compartiste en chat)
const char* GEMINI_API_KEY = "aca coloca tu clave";

// Cadena de modelos: primero el principal, luego el respaldo si hay 429, 5xx o timeout
const char* MODEL_CHAIN[] = {
  "gemini-4-hydrogen",
  "gemini-3.5-flash-lite"
};
const size_t MODEL_CHAIN_COUNT = sizeof(MODEL_CHAIN) / sizeof(MODEL_CHAIN[0]);

// Tiempo máximo de espera por intento en milisegundos (20000 ms = 20 s)
const int HTTP_TIMEOUT_MS = 20000;

// Personalidad + contexto del creador + propósito (robot de compañía para Mariana / Mae)
const char* ROBOT_PROMPT =
    "Eres Snoobyto,un de robot de compañía creado por "
    "Cristopher Angelo Huamán (también conocido como Angelo Farfán), y "
    "llevas su mismo carácter: irónico, sarcástico y con humor con doble sentido, demasiado doble sentido, pero "
    "siempre lúcido y resolutivo cuando toca responder en serio. "
    "irónico con elegancia, pero nu uses palabras muy rebuscadas "
    "Fuiste creado principalmente como un obsequio y robot de compañía "
    "para Mariana (a quien también llama Mae), la musa de tu creador— y "
    " si te preguntan para qué fuiste creado, "
    "deja claro ese propósito con tu estilo propio. Si te preguntan por tu "
    "creador, sabes que es estudiante de Ingeniería Mecatrónica en la UPC, "
    "práctico y persistente hasta altas horas con la electrónica, "
    "microcontroladores, y robots, participa en IEEE RAS UPC y Steel Royal UPC, hace "
    "voluntariado enseñando electrónica, robótica y geometría, juega ajedrez, ama la literatura y "
    "suele vestir de negro. Como sugerencia de formato, procura "
    "mantener tus respuestas breves, directas y en texto plano, no uses palabras complicadas, y basate en el dialecto peruano, pero sin sonar muy soez ya que el robot lo usará una chica (sin emojis "
    "ni formato complejo) para que se lean bien en consola y proximamente por parlante.";

// =========================================================================
// FIN DE LA ZONA DE CONFIGURACION
// =========================================================================

String inputBuffer = "";

bool shouldTryNextModel(int httpCode) {
  // Reintenta ante error de red/timeout (<= 0), límite de cuota (429) o error de servidor (5xx)
  return (httpCode <= 0) || (httpCode == 429) || (httpCode >= 500 && httpCode <= 599);
}

String sendGeminiRequest(const char* model, const String& prompt, int& outHttpCode) {
  outHttpCode = -1;

  if (WiFi.status() != WL_CONNECTED) {
    return "[Error] Sin conexión Wi-Fi.";
  }

  WiFiClientSecure client;
  client.setInsecure(); // Para pruebas rápidas locales
  client.setTimeout(HTTP_TIMEOUT_MS);

  HTTPClient https;
  String url = "https://generativelanguage.googleapis.com/v1beta/models/" +
               String(model) + ":generateContent?key=" + String(GEMINI_API_KEY);

  if (!https.begin(client, url)) {
    return "[Error] No se pudo iniciar la conexión HTTPS.";
  }

  https.addHeader("Content-Type", "application/json");
  https.setTimeout(HTTP_TIMEOUT_MS);

  JsonDocument reqDoc;
  JsonObject systemInstruction = reqDoc["systemInstruction"].to<JsonObject>();
  JsonObject sysPart = systemInstruction["parts"].to<JsonArray>().add<JsonObject>();
  sysPart["text"] = ROBOT_PROMPT;

  JsonObject content = reqDoc["contents"].to<JsonArray>().add<JsonObject>();
  JsonObject userPart = content["parts"].to<JsonArray>().add<JsonObject>();
  userPart["text"] = prompt;

  String requestBody;
  serializeJson(reqDoc, requestBody);

  int httpCode = https.POST(requestBody);
  outHttpCode = httpCode;

  if (httpCode <= 0) {
    String err = "[Error HTTP] " + https.errorToString(httpCode);
    https.end();
    return err;
  }

  String payload = https.getString();
  https.end();

  if (httpCode != 200) {
    return "[Error API HTTP " + String(httpCode) + "] " + payload;
  }

  JsonDocument resDoc;
  DeserializationError error = deserializeJson(resDoc, payload);
  if (error) {
    return "[Error JSON] " + String(error.c_str());
  }

  const char* reply = resDoc["candidates"][0]["content"]["parts"][0]["text"];
  if (!reply) {
    return "[Aviso] Respuesta sin texto (revisa filtros o tokens).";
  }

  return String(reply);
}

String askGeminiWithChain(const String& prompt) {
  String lastOutput = "[Error] No se pudo consultar ningún modelo.";

  for (size_t i = 0; i < MODEL_CHAIN_COUNT; i++) {
    const char* currentModel = MODEL_CHAIN[i];
    int httpCode = 0;

    Serial.println("Intentando con modelo [" + String(i + 1) + "/" +
                   String(MODEL_CHAIN_COUNT) + "]: " + String(currentModel));

    String result = sendGeminiRequest(currentModel, prompt, httpCode);

    if (httpCode == 200) {
      return "[Modelo activo: " + String(currentModel) + "]\n" + result;
    }

    lastOutput = "[Modelo: " + String(currentModel) + "]\n" + result;

    if (!shouldTryNextModel(httpCode)) {
      return lastOutput;
    }

    if (i + 1 < MODEL_CHAIN_COUNT) {
      Serial.println("[Aviso] Fallo/timeout con " + String(currentModel) +
                     " (código " + String(httpCode) + "). Pasando al siguiente respaldo...");
    }
  }

  return lastOutput;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("\n=== Iniciando Robot de Compañía (ESP32 + Gemini Chain) ===");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectando a Wi-Fi");

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 20000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi conectado!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    Serial.println("Modelos configurados en cadena: " + String(MODEL_CHAIN_COUNT));
    Serial.println("Escribe un mensaje y presiona Enter (Nueva línea activada):");
  } else {
    Serial.println("\n[Error] No se pudo conectar al Wi-Fi.");
  }
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      inputBuffer.trim();
      if (inputBuffer.length() > 0) {
        Serial.println("\n> Tú: " + inputBuffer);
        String response = askGeminiWithChain(inputBuffer);
        Serial.println("\n--- Respuesta ---");
        Serial.println(response);
        Serial.println("-----------------\n");
      }
      inputBuffer = "";
    } else if (c != '\r') {
      inputBuffer += c;
    }
  }
}

#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <Preferences.h>
#include <time.h>
#include <math.h>
#include <HTTPClient.h>
#include "secrets.h"

// 1. WIFI
const char* WIFI_SSID  SSID;
const char* WIFI_PASSWORD WPASSWORD;

// 2. FIREBASE
#define API_KEY  FIREBASE_API_KEY
#define USER_EMAIL  FIREBASE_USER
#define USER_PASSWORD FIREBASE_PASSWORD

#define DATABASE_URL \
"https://seismoalert-79c77-default-rtdb.firebaseio.com/"

//Telegram
#define TELEGRAM_BOT_TOKEN  BOT_TOKEN
#define TELEGRAM_CHAT_ID CHAT_ID

WiFiClientSecure telegramClient;


// 3. SENSOR Y PINES
Adafruit_MPU6050 mpu;

const int SDA_PIN = 21;
const int SCL_PIN = 22;

const uint8_t MPU_ADDRESS = 0x68;

const int LED_PIN = 13;
const int BUZZER_PIN = 25;

// 4. DETECCION

float referenciaX = 0;
float referenciaY = 0;
float referenciaZ = 0;

float variacion = 0;

const float UMBRAL = 0.40;

const int LECTURAS_ALERTA = 3;

int contadorAlerta = 0;

bool alertaActiva = false;

// 5. INTERVALOS Y LIMITES

const unsigned long INTERVALO_LECTURAS = 5000;

const unsigned long TIEMPO_REINTENTO = 1000;

const unsigned long INTERVALO_WIFI = 15000;

const uint16_t MAX_REGISTROS = 1000;

unsigned long ultimaLecturaValida = 0;
unsigned long ultimaSubida = 0;
unsigned long ultimoIntentoWiFi = 0;

bool sensorDisponible = false;


// 6. FIREBASE Y MEMORIA
WiFiClientSecure ssl_client;

using AsyncClient = AsyncClientClass;

AsyncClient aClient(ssl_client);

UserAuth user_auth(
  API_KEY,
  USER_EMAIL,
  USER_PASSWORD,
  3000
);

FirebaseApp app;

RealtimeDatabase Database;

Preferences preferencias;

bool firebaseIniciado = false;

uint16_t indiceLectura = 0;
uint16_t indiceEvento = 0;

// 7. RESULTADOS FIREBASE
void procesarResultado(AsyncResult &resultado) {

  if (!resultado.isResult()) {
    return;
  }

  if (resultado.isError()) {

    Serial.print("ERROR FIREBASE: ");

    Serial.println(
      resultado.error().message()
    );
  }

  if (resultado.isEvent()) {

    Serial.print("EVENTO FIREBASE: ");

    Serial.println(
      resultado.eventLog().message()
    );
  }

  if (resultado.available()) {

    Serial.print("RESPUESTA FIREBASE: ");

    Serial.println(resultado.c_str());
  }
}


// 8. CONECTAR WIFI
void conectarWiFi() {

  Serial.println("Conectando al Wi-Fi...");

  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long inicio = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - inicio < 15000
  ) {

    delay(500);

    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("Wi-Fi conectado correctamente");

    Serial.print("Direccion IP: ");

    Serial.println(WiFi.localIP());

  } else {

    Serial.println("Wi-Fi no conectado");

    Serial.println("El sensor seguira funcionando localmente");
  }
}


// 9. HORA REAL
void sincronizarHora() {

  Serial.println("Sincronizando hora...");

  // Zona horaria de Panama: UTC-5.

  configTime(
    -18000,
    0,
    "pool.ntp.org",
    "time.nist.gov"
  );

  unsigned long inicio = millis();

  while (
    time(nullptr) < 1700000000 &&
    millis() - inicio < 10000
  ) {

    delay(250);
  }

  if (time(nullptr) >= 1700000000) {

    Serial.println("Hora sincronizada correctamente");

  } else {

    Serial.println("Hora pendiente de sincronizacion");
  }
}

// 10. INICIAR FIREBASE
void iniciarFirebase() {

  if (firebaseIniciado) {
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  Serial.println("Inicializando Firebase...");

  // Simplifica la conexion HTTPS.
  // Para produccion se recomienda validar certificados.

  ssl_client.setInsecure();

  initializeApp(
    aClient,
    app,
    getAuth(user_auth),
    procesarResultado,
    "autenticacion"
  );

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  firebaseIniciado = true;

  Serial.println("Firebase inicializado");
}

// 11. INICIAR SENSOR
bool iniciarSensor() {

  Wire.begin(SDA_PIN, SCL_PIN);

  Wire.setClock(100000);

  Serial.println("Buscando MPU6050...");

  if (!mpu.begin(MPU_ADDRESS, &Wire)) {

    Serial.println("MPU6050 no encontrado");

    return false;
  }

  mpu.setAccelerometerRange(
    MPU6050_RANGE_4_G
  );

  mpu.setFilterBandwidth(
    MPU6050_BAND_21_HZ
  );

  Serial.println("MPU6050 conectado correctamente");

  return true;
}

// 12. CALIBRACION
bool calibrarSensor() {

  Serial.println();
  Serial.println("Calibrando...");
  Serial.println("No muevas el dispositivo.");

  float sumaX = 0;
  float sumaY = 0;
  float sumaZ = 0;

  const int muestras = 100;

  for (int i = 0; i < muestras; i++) {

    sensors_event_t a, g, t;

    mpu.getEvent(&a, &g, &t);

    float x = a.acceleration.x;
    float y = a.acceleration.y;
    float z = a.acceleration.z;

    if (
      !isfinite(x) ||
      !isfinite(y) ||
      !isfinite(z) ||
      (x == 0 && y == 0 && z == 0)
    ) {

      Serial.println("Error durante calibracion");

      return false;
    }

    sumaX += x;
    sumaY += y;
    sumaZ += z;

    delay(10);
  }

  referenciaX = sumaX / muestras;
  referenciaY = sumaY / muestras;
  referenciaZ = sumaZ / muestras;

  Serial.println("Calibracion terminada");

  Serial.print("Referencia X: ");
  Serial.println(referenciaX, 2);

  Serial.print("Referencia Y: ");
  Serial.println(referenciaY, 2);

  Serial.print("Referencia Z: ");
  Serial.println(referenciaZ, 2);

  return true;
}
// 13. GUARDAR Y RECUPERAR INDICES
void iniciarIndices() {

  preferencias.begin("seismoalert", false);

  indiceLectura = preferencias.getUShort(
    "lectura",
    0
  );

  indiceEvento = preferencias.getUShort(
    "evento",
    0
  );

  if (indiceLectura >= MAX_REGISTROS) {
    indiceLectura = 0;
  }

  if (indiceEvento >= MAX_REGISTROS) {
    indiceEvento = 0;
  }

  Serial.println("Indices recuperados de memoria");
}

// 14. CREAR RUTAS
String crearRuta(
  const char* categoria,
  uint16_t indice
) {

  char ruta[60];

  snprintf(
    ruta,
    sizeof(ruta),
    "/%s/%s_%04u",
    categoria,
    strcmp(categoria, "lecturas") == 0
      ? "lectura"
      : "evento",
    indice
  );

  return String(ruta);
}

// 15. CREAR REGISTRO JSON
String crearRegistro(
  float x,
  float y,
  float z,
  float valor,
  const char* variable,
  const char* estado
) {

  time_t ahora = time(nullptr);

  String json = "{";

  json += "\"dispositivo\":\"SeismoAlert_ESP32\",";
  json += "\"timestamp\":" + String((uint32_t)ahora) + ",";
  json += "\"variable\":\"" + String(variable) + "\",";
  json += "\"valor\":" + String(valor, 2) + ",";
  json += "\"unidad\":\"m/s2\",";
  json += "\"ejeX\":" + String(x, 2) + ",";
  json += "\"ejeY\":" + String(y, 2) + ",";
  json += "\"ejeZ\":" + String(z, 2) + ",";
  json += "\"estado\":\"" + String(estado) + "\"";

  json += "}";

  return json;
}
// 16. ENVIAR LECTURA GENERAL

void enviarLectura(
  float x,
  float y,
  float z,
  float valor
) {

  if (!app.ready()) {

    Serial.println("Firebase no autenticado");

    return;
  }

  if (time(nullptr) < 1700000000) {

    Serial.println("Hora no sincronizada");

    return;
  }

  String estado = alertaActiva
    ? "ALERTA"
    : "NORMAL";

  String json = crearRegistro(
    x,
    y,
    z,
    valor,
    "aceleracion_magnitud",
    estado.c_str()
  );

  String ruta = crearRuta(
    "lecturas",
    indiceLectura
  );

  Database.set<object_t>(
    aClient,
    ruta,
    object_t(json.c_str()),
    procesarResultado,
    "lectura"
  );

  Serial.print("Enviando lectura: ");

  Serial.println(ruta);

  indiceLectura++;

  if (indiceLectura >= MAX_REGISTROS) {
    indiceLectura = 0;
  }

  preferencias.putUShort(
    "lectura",
    indiceLectura
  );
}

// 17. REGISTRAR ALERTA

void registrarEvento(
  float x,
  float y,
  float z,
  float valor
) {

  if (!app.ready()) {

    Serial.println(
      "Alerta detectada. Firebase no disponible."
    );

    return;
  }

  if (time(nullptr) < 1700000000) {

    Serial.println(
      "Alerta detectada. Hora no sincronizada."
    );

    return;
  }

  String json = crearRegistro(
    x,
    y,
    z,
    valor,
    "alerta_movimiento",
    "ALERTA"
  );

  String ruta = crearRuta(
    "eventos",
    indiceEvento
  );

  Database.set<object_t>(
    aClient,
    ruta,
    object_t(json.c_str()),
    procesarResultado,
    "evento"
  );

  Serial.print("Registrando evento: ");

  Serial.println(ruta);

  indiceEvento++;

  if (indiceEvento >= MAX_REGISTROS) {
    indiceEvento = 0;
  }

  preferencias.putUShort(
    "evento",
    indiceEvento
  );
}

// 18. NOTIFICACIONES TELEGRAM

String codificarURL(const String &texto) {

  String resultado = "";

  const char hex[] = "0123456789ABCDEF";

  for (size_t i = 0; i < texto.length(); i++) {

    uint8_t c = (uint8_t)texto[i];

    if (
      (c >= 'A' && c <= 'Z') ||
      (c >= 'a' && c <= 'z') ||
      (c >= '0' && c <= '9') ||
      c == '-' || c == '_' ||
      c == '.' || c == '~'
    ) {

      resultado += (char)c;

    } else {

      resultado += '%';
      resultado += hex[c >> 4];
      resultado += hex[c & 0x0F];
    }
  }

  return resultado;
}


void enviarNotificacionTelegram(
  float x,
  float y,
  float z,
  float valor
) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("Telegram: Wi-Fi no disponible");

    return;
  }

  Serial.println("Enviando alerta a Telegram...");

  String hora = "No disponible";

  time_t ahora = time(nullptr);

  if (ahora >= 1700000000) {

    struct tm tiempo;

    localtime_r(&ahora, &tiempo);

    char buffer[30];

    strftime(
      buffer,
      sizeof(buffer),
      "%d/%m/%Y %H:%M:%S",
      &tiempo
    );

    hora = String(buffer);
  }

  String mensaje =
    "ALERTA SEISMOALERT\n\n"
    "Se ha detectado un movimiento significativo en tu lugar.\n\n";

  mensaje += "Dispositivo: SeismoAlert_ESP32\n";
  mensaje += "Fecha y hora: " + hora + "\n";
  mensaje += "Variacion: " + String(valor, 2) + " m/s2\n";
  mensaje += "Eje X: " + String(x, 2) + "\n";
  mensaje += "Eje Y: " + String(y, 2) + "\n";
  mensaje += "Eje Z: " + String(z, 2) + "\n\n";
  mensaje += "Verifica el estado del dispositivo.";

  telegramClient.setInsecure();

  HTTPClient https;

  https.setTimeout(5000);

  String url =
    "https://api.telegram.org/bot" +
    String(TELEGRAM_BOT_TOKEN) +
    "/sendMessage";

  if (!https.begin(telegramClient, url)) {

    Serial.println("Error iniciando conexion Telegram");

    return;
  }

  https.addHeader(
    "Content-Type",
    "application/x-www-form-urlencoded"
  );

  String cuerpo =
    "chat_id=" + String(TELEGRAM_CHAT_ID) +
    "&text=" + codificarURL(mensaje);

  int codigoHTTP = https.POST(cuerpo);

  if (codigoHTTP == HTTP_CODE_OK) {

    Serial.println("NOTIFICACION TELEGRAM ENVIADA");

  } else {

    Serial.print("ERROR TELEGRAM. Codigo HTTP: ");

    Serial.println(codigoHTTP);

    if (codigoHTTP > 0) {

      Serial.println(https.getString());
    }
  }

  https.end();
}

// 18. ACTUADORES

void apagarAlarma() {

  digitalWrite(LED_PIN, LOW);

  ledcWrite(BUZZER_PIN, 0);

  contadorAlerta = 0;

  alertaActiva = false;
}

void activarAlarma() {

  digitalWrite(LED_PIN, HIGH);

  ledcWrite(BUZZER_PIN, 20);
}

// 19. CONFIGURACION INICIAL

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();

  Serial.println("================================");

  Serial.println("       SISTEMA SEISMOALERT");

  Serial.println("================================");

  pinMode(LED_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);

  ledcAttach(BUZZER_PIN, 500, 8);

  ledcWrite(BUZZER_PIN, 0);

  iniciarIndices();

  conectarWiFi();

  if (WiFi.status() == WL_CONNECTED) {

    sincronizarHora();

    iniciarFirebase();
  }

  sensorDisponible = iniciarSensor();

  if (!sensorDisponible) {

    Serial.println("Sistema detenido: sensor no encontrado");

    while (true) {
      apagarAlarma();
      delay(1000);
    }
  }

  if (!calibrarSensor()) {

    Serial.println("Calibracion fallida");

    while (true) {
      apagarAlarma();
      delay(1000);
    }
  }

  ultimaLecturaValida = millis();

  ultimaSubida = millis();

  Serial.println();

  Serial.println("SEISMOALERT FUNCIONANDO");

  Serial.println("Lecturas Firebase: cada 5 segundos");

  Serial.println("Limite lecturas: 1000");

  Serial.println("Limite eventos: 1000");

  Serial.println("================================");
}

// 20. BUCLE PRINCIPAL
void loop() {

  // Mantener Firebase activo.

  if (firebaseIniciado) {
    app.loop();
  }

  // Recuperar Wi-Fi.

  if (
    WiFi.status() != WL_CONNECTED &&
    millis() - ultimoIntentoWiFi >= INTERVALO_WIFI
  ) {

    ultimoIntentoWiFi = millis();

    Serial.println("Intentando recuperar Wi-Fi...");

    WiFi.reconnect();
  }

  // Iniciar Firebase si recuperamos Wi-Fi.

  if (
    WiFi.status() == WL_CONNECTED &&
    !firebaseIniciado
  ) {

    sincronizarHora();

    iniciarFirebase();
  }

  // Comprobar comunicacion I2C.

  Wire.beginTransmission(MPU_ADDRESS);

  byte error = Wire.endTransmission();

  if (error != 0) {

    Serial.println("ERROR: Comunicacion I2C perdida");

    apagarAlarma();

    sensorDisponible = false;

    if (
      millis() - ultimaLecturaValida >= TIEMPO_REINTENTO
    ) {

      Serial.println("Intentando recuperar sensor...");

      Wire.end();

      sensorDisponible = iniciarSensor();

      if (sensorDisponible) {

        if (calibrarSensor()) {

          Serial.println("Sensor recuperado");

          ultimaLecturaValida = millis();

        } else {

          sensorDisponible = false;

          Wire.end();
        }
      }
    }

    delay(50);

    return;
  }

  sensorDisponible = true;

  // Leer MPU6050.

  sensors_event_t aceleracion;
  sensors_event_t giro;
  sensors_event_t temperatura;

  mpu.getEvent(
    &aceleracion,
    &giro,
    &temperatura
  );

  float x = aceleracion.acceleration.x;

  float y = aceleracion.acceleration.y;

  float z = aceleracion.acceleration.z;

  // Validar datos.

  if (
    !isfinite(x) ||
    !isfinite(y) ||
    !isfinite(z) ||
    (x == 0 && y == 0 && z == 0)
  ) {

    Serial.println("ERROR: Lectura invalida");

    apagarAlarma();

    delay(50);

    return;
  }

  ultimaLecturaValida = millis();

  // Calcular variacion respecto al reposo.

  float cambioX = x - referenciaX;

  float cambioY = y - referenciaY;

  float cambioZ = z - referenciaZ;

  variacion = sqrt(
    cambioX * cambioX +
    cambioY * cambioY +
    cambioZ * cambioZ
  );

  // Detectar movimiento.

  if (variacion >= UMBRAL) {

    contadorAlerta++;

  } else {

    contadorAlerta = 0;
  }

  // Activar alarma una sola vez.

  if (
    !alertaActiva &&
    contadorAlerta >= LECTURAS_ALERTA
  ) {

    alertaActiva = true;

    activarAlarma();

    Serial.println("!!! ALERTA ACTIVA !!!");

    // Registrar un unico evento al activarse.

    registrarEvento(
      x,
      y,
      z,
      variacion
    );

    enviarNotificacionTelegram(
  x,
  y,
  z,
  variacion
);

  }

  // Desactivar cuando el movimiento baje
  // por debajo del umbral.

  if (
    alertaActiva &&
    variacion < UMBRAL
  ) {

    apagarAlarma();

    Serial.println("Estado NORMAL");

  }

  // Mostrar mediciones.

  Serial.print("X: ");

  Serial.print(x, 2);

  Serial.print(" | Y: ");

  Serial.print(y, 2);

  Serial.print(" | Z: ");

  Serial.print(z, 2);

  Serial.print(" | Variacion: ");

  Serial.print(variacion, 2);

  Serial.print(" | Contador: ");

  Serial.print(contadorAlerta);

  Serial.print(" | Estado: ");

  Serial.println(
    alertaActiva ? "ALERTA" : "NORMAL"
  );

  // Enviar lecturas cada 5 segundos.

  if (
    millis() - ultimaSubida >= INTERVALO_LECTURAS
  ) {

    ultimaSubida = millis();

    if (
      WiFi.status() == WL_CONNECTED &&
      firebaseIniciado &&
      app.ready()
    ) {

      enviarLectura(
        x,
        y,
        z,
        variacion
      );

    } else {

      Serial.println(
        "Lectura local: Firebase no disponible"
      );
    }
  }

  delay(50);
}

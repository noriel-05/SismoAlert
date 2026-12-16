# SeismoAlert 🌐

**Sistema IoT de detección de vibraciones y generación de alertas**

SeismoAlert es un prototipo IoT desarrollado con un ESP32 y un sensor
MPU6050 para detectar movimientos y vibraciones. Cuando la variación de
aceleración supera un umbral establecido, el sistema activa un LED y un
buzzer, registra el evento en Firebase Realtime Database y envía una
notificación mediante Telegram.

También incluye un panel web que permite consultar las mediciones y
revisar el historial de eventos.

## Características principales

-   Detección de vibraciones mediante el sensor MPU6050.
-   Procesamiento de mediciones en un ESP32.
-   Comunicación mediante Wi-Fi y HTTP.
-   Almacenamiento de lecturas y eventos en Firebase Realtime Database.
-   Autenticación mediante Firebase Authentication.
-   Panel web con gráficas y tablas históricas.
-   Alertas visuales mediante un LED rojo.
-   Alertas sonoras mediante un buzzer.
-   Notificaciones remotas mediante Telegram Bot API.
-   Reconexión Wi-Fi cuando se pierde la conexión.

## Tecnologías y componentes

### Hardware

  Componente                   Función
  ---------------------------- -------------------------------------------------
  ESP32 DevKit                 Procesa las mediciones y se conecta a internet.
  MPU6050                      Mide la aceleración en los ejes X, Y y Z.
  LED rojo                     Proporciona una alerta visual.
  Buzzer                       Proporciona una alerta sonora.
  Transistor S8550             Permite activar el buzzer desde el ESP32.
  Resistencias                 Limitan la corriente del circuito.
  Protoboard y cables Dupont   Permiten realizar las conexiones.

### Software y tecnologías

-   Arduino IDE 2.3.11
-   ESP32 by Espressif Systems (paquete de placas)
-   C++
-   Wi-Fi y HTTP
-   Firebase Realtime Database
-   Firebase Authentication
-   HTML, CSS y JavaScript
-   Chart.js
-   Telegram Bot API

## Entorno de desarrollo y bibliotecas

El programa del ESP32 utiliza los siguientes encabezados:

  -----------------------------------------------------------------------
  Biblioteca                          Función
  ----------------------------------- -----------------------------------
  `Wire.h`                            Comunicación I2C con el MPU6050.

  `Adafruit_MPU6050.h`                Lectura de datos del sensor
                                      MPU6050.

  `Adafruit_Sensor.h`                 Interfaz de sensores de Adafruit.

  `WiFi.h`                            Conexión del ESP32 a una red Wi-Fi.

  `WiFiClientSecure.h`                Comunicación segura mediante TLS.

  `FirebaseClient.h`                  Autenticación y comunicación con
                                      Firebase.

  `Preferences.h`                     Almacenamiento de preferencias en
                                      la memoria del ESP32.

  `time.h`                            Gestión de fecha y hora.

  `math.h`                            Operaciones matemáticas para los
                                      cálculos de aceleración.

  `HTTPClient.h`                      Envío de solicitudes HTTP.
  -----------------------------------------------------------------------

`Wire.h`, `WiFi.h`, `WiFiClientSecure.h`, `Preferences.h`, `time.h`,
`math.h` y `HTTPClient.h` forman parte del entorno de Arduino/paquete de
placas ESP32 utilizado. Las bibliotecas Adafruit MPU6050, Adafruit
Unified Sensor y FirebaseClient deben instalarse desde el Administrador
de bibliotecas de Arduino IDE.


## Arquitectura del sistema

El funcionamiento general sigue este proceso:

1.  El sensor MPU6050 mide la aceleración en los ejes X, Y y Z.
2.  El ESP32 procesa las mediciones y calcula la variación respecto a la
    referencia obtenida durante la calibración inicial.
3.  Los datos se envían a Firebase mediante solicitudes HTTP.
4.  El panel web consulta Firebase y presenta las mediciones y gráficas.
5.  Cuando se detecta una vibración significativa, el ESP32 activa el
    LED y el buzzer, registra el evento y envía una notificación por
    Telegram.

**Flujo de datos:**

``` text
MPU6050 ──I2C──> ESP32 ──HTTP──> Firebase ──> Panel web
                   │
                   ├──> LED rojo y buzzer
                   └──> Telegram
```

El panel web obtiene los datos desde Firebase; no se comunica
directamente con el ESP32.

## Parámetros del sistema

  Parámetro                        Valor
  -------------------------------- ----------------------------
  Umbral de alerta                 0,40 m/s²
  Intervalo de envío de lecturas   Aproximadamente 5 segundos
  Máximo de lecturas almacenadas   1.000
  Máximo de eventos almacenados    1.000
  Dispositivos contemplados        1
  Comunicación                     Wi-Fi mediante HTTP

La alerta se activa cuando la variación supera el umbral durante varias
lecturas consecutivas. Esto ayuda a reducir las falsas alarmas.

El equipo calibra el sensor al encenderse, por lo que debe permanecer
quieto durante ese proceso.

## Base de datos

Se utiliza Firebase Realtime Database para almacenar la información en
formato JSON. Los datos se organizan en dos nodos:

### `/lecturas`

Almacena el historial de mediciones. Cada registro contiene:

-   `dispositivo`: identificador del dispositivo.
-   `timestamp`: fecha y hora en milisegundos Unix.
-   `variable`: tipo de medición.
-   `valor`: variación de aceleración.
-   `unidad`: unidad de medida (`m/s2`).
-   `ejeX`, `ejeY`, `ejeZ`: aceleración registrada en cada eje.
-   `estado`: estado de la lectura (`NORMAL` o `ALERTA`).

### `/eventos`

Almacena únicamente las alertas detectadas. Cada registro contiene:

-   `dispositivo`
-   `timestamp`
-   `variable`
-   `valor`
-   `unidad`
-   `estado`

Cada nodo conserva un máximo de 1.000 registros. Al alcanzar el límite,
el programa reutiliza posiciones existentes para evitar que la base de
datos crezca sin control.

### Seguridad

Firebase Authentication utiliza correo y contraseña. El usuario del
ESP32 tiene permisos de escritura y los usuarios autenticados pueden
consultar los datos de acuerdo con las reglas configuradas en la base de
datos. Las reglas también validan los campos y sus tipos.

## Panel de administración

El panel web permite consultar el estado del dispositivo y visualizar la
información almacenada en Firebase.

Incluye:

-   Tarjetas de resumen del estado actual (`NORMAL` o `ALERTA`).
-   Última variación de aceleración y umbral.
-   Valores de aceleración en los tres ejes.
-   Fecha y hora de la última lectura.
-   Indicador de conexión del dispositivo: aparece en línea si la última
    lectura tiene menos de 15 segundos.
-   Gráfica histórica de variación con una línea que representa el
    umbral.
-   Gráfica de aceleración de los ejes X, Y y Z.
-   Selector para consultar las últimas 30, 60, 120 o 300 lecturas.
-   Tabla con los últimos 30 eventos.
-   Historial de las últimas 20 mediciones.

Las gráficas se implementaron utilizando Chart.js. El panel inicia
sesión en Firebase con el usuario configurado para su consulta.

## Conexiones del circuito

  Componente   Señal        Pin del ESP32
  ------------ ------------ ---------------
  MPU6050      SDA          GPIO 21
  MPU6050      SCL          GPIO 22
  LED rojo     Encendido    GPIO 13
  Buzzer       Activación   GPIO 25

El circuito se monta en una protoboard. Consulta el esquema o la
documentación del proyecto para verificar las conexiones de alimentación
y los componentes auxiliares.

## Estructura del proyecto

La estructura puede variar según los archivos incluidos en el
repositorio. Como referencia:

``` text
SeismoAlert/
├── ESP32/
│   ├── SeismoAlert.ino
│   ├── secrets.example.h
│   └── secrets.h             # Archivo local, no se sube a GitHub
├── Panel/
│   ├── index.html
│   ├── css/
│   └── js/
│       ├── app.js
│       ├── config.example.js
│       └── config.js         # Archivo local, no se sube a GitHub
├── Documentacion/
├── .gitignore
└── README.md
```

Los nombres y subcarpetas deben ajustarse a la estructura real del
repositorio.

## Instalación y ejecución

### Requisitos previos

-   Arduino IDE 2.3.11.
-   Paquete de placas ESP32 by Espressif Systems.
-   Placa ESP32 compatible.
-   Circuito armado según las conexiones indicadas.
-   Bibliotecas Adafruit MPU6050, Adafruit Unified Sensor y
    FirebaseClient.
-   Proyecto y credenciales de Firebase.
-   Bot de Telegram creado mediante BotFather.
-   Red Wi-Fi de 2,4 GHz.
-   Visual Studio Code y Live Server para ejecutar el panel web.

### 1. Obtener el proyecto

Clona el repositorio o descarga sus archivos. Abre la carpeta del
proyecto.

### 2. Configurar el ESP32

1.  Abre Arduino IDE.
2.  Instala el paquete de placas ESP32 by Espressif Systems desde el
    Administrador de placas.
3.  Instala Adafruit MPU6050, Adafruit Unified Sensor y FirebaseClient
    desde el Administrador de bibliotecas.
4.  Crea `ESP32/secrets.h` a partir de `ESP32/secrets.example.h`.
5.  Completa el archivo local con el nombre y contraseña de la red
    Wi-Fi, la API Key de Firebase, el correo y contraseña del usuario
    del ESP32, y los datos del bot y del chat de Telegram.
6.  Comprueba que la URL de Firebase configurada en el programa
    corresponda a tu proyecto.
7.  Selecciona la placa ESP32 correspondiente y carga el programa.
8.  Mantén el dispositivo quieto al encenderlo mientras se calibra el
    sensor.

**No compartas ni subas `secrets.h`: contiene credenciales privadas.**

### 3. Configurar Firebase

1.  Crea un proyecto en Firebase.
2.  Activa Firebase Realtime Database.
3.  Habilita el método de autenticación por correo y contraseña.
4.  Crea los usuarios correspondientes al ESP32 y al panel.
5.  Configura las reglas de seguridad para limitar los permisos de
    lectura y escritura.
6.  Comprueba que el ESP32 pueda autenticarse y registrar datos en
    `/lecturas` y `/eventos`.

Los nodos se crean automáticamente cuando se guardan los primeros
registros.

### 4. Configurar Telegram

1.  Abre Telegram y busca BotFather.
2.  Crea un bot utilizando `/newbot`.
3.  Guarda el token proporcionado por BotFather.
4.  Inicia una conversación con el bot.
5.  Obtén el identificador del chat que recibirá las alertas.
6.  Coloca ambos valores en el archivo local `ESP32/secrets.h`.

Mantén el token privado y no lo publiques en el repositorio.

### 5. Configurar y ejecutar el panel web

1.  Crea `Panel/js/config.js` a partir de `Panel/js/config.example.js`.
2.  Completa la configuración de Firebase y los datos del usuario del
    panel.
3.  Abre la carpeta `Panel` en Visual Studio Code.
4.  Ejecuta `index.html` con Live Server.
5.  Inicia sesión y comprueba que el panel reciba las mediciones desde
    Firebase.

No subas `config.js` si contiene credenciales o configuración privada.

## Pruebas realizadas

Durante el desarrollo se trabajó en:

-   Reconocimiento y lectura del sensor MPU6050.
-   Comunicación I2C entre el sensor y el ESP32.
-   Conexión Wi-Fi.
-   Comunicación HTTP con Firebase.
-   Registro de lecturas y eventos.
-   Activación del LED y el buzzer.
-   Envío de mensajes mediante Telegram.
-   Visualización de datos y gráficas en el panel web.

## Limitaciones

SeismoAlert es un prototipo académico y no un detector sísmico
certificado.

-   No predice terremotos.
-   No sustituye los sistemas oficiales de alerta.
-   No distingue entre vibraciones producidas por terremotos y otros
    movimientos, como golpes.
-   Necesita conexión Wi-Fi para almacenar datos y enviar
    notificaciones.
-   El LED y el buzzer son controlados directamente por el ESP32 y no
    desde el panel web.
-   El sistema contempla un solo dispositivo.

## Integrantes y aportes

  -----------------------------------------------------------------------
  Integrante                          Aporte
  ----------------------------------- -----------------------------------
  Noriel Ordoñez                      Planteamiento del proyecto:
                                      descripción, objetivos,
                                      componentes, arquitectura general y
                                      pasos de instalación.

  Kehysmer Hernández                  Base de datos Firebase, estructura,
                                      reglas de seguridad, usuarios y
                                      panel web con gráficas y tablas.

  Isabella Bernal                     Programación del ESP32: sensor,
                                      LED, buzzer, conexión Wi-Fi, envío
                                      a Firebase, alertas por Telegram y
                                      pruebas.

  Missel Almanza                      Organización de la documentación y
                                      elaboración del informe.
  -----------------------------------------------------------------------

## Contexto académico

Proyecto desarrollado como parte de la asignatura **Desarrollo de
Software VIII**, enfocado en la implementación de tecnologías IoT para
la detección de vibraciones, almacenamiento de datos y generación de
alertas.

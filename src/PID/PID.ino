#include <Arduino_FreeRTOS.h>
#include "FastLED.h"
#define PIN_RBGLED 4
#define NUM_LEDS 1
CRGB leds[NUM_LEDS];

#define PIN_ITR20001_LEFT   A2
#define PIN_ITR20001_MIDDLE A1
#define PIN_ITR20001_RIGHT  A0

#define PIN_Motor_STBY 3
#define PIN_Motor_AIN_1 7   // derecha: HIGH adelante
#define PIN_Motor_PWMA 5
#define PIN_Motor_BIN_1 8   // izquierda: HIGH adelante
#define PIN_Motor_PWMB 6

unsigned long tiempoInicio = 0.0;
volatile float tiempoEncendido = 0.0;
bool estabaEnLinea = false;
bool lineaLostEnviado = false;

volatile unsigned long totalCiclos = 0;
volatile unsigned long ciclosEnLinea = 0;

// Ultrasonido
const int PIN_TRIGGER = 13;
const int PIN_ECHO = 12;
const float V_SOUND_AIR = 0.0343f; // cm / us
volatile bool flagUS = false;
float distance = 0.0f;
long duration = 0;

// Ajustes
const int   BASE   = 250;    
const float KP     = 0.155;   
const float KI     = 0.001;    
const float KD     = 1.25;   
const int   FONDO  = 750;    
const int   MIN_LINEA = 30; 

float errorPrev = 0;
float integral  = 0;
float ultimoError = 0;

TaskHandle_t handleControl = NULL;
TaskHandle_t handleTick = NULL;

void TaskControl(void *pvParameters);
void TaskUltrasonido(void *pvParameters);
void TaskPing(void *pvParameters);

void setup() {
  Serial.begin(9600);
  pinMode(PIN_Motor_STBY, OUTPUT);
  pinMode(PIN_Motor_AIN_1, OUTPUT);
  pinMode(PIN_Motor_PWMA, OUTPUT);
  pinMode(PIN_Motor_BIN_1, OUTPUT);
  pinMode(PIN_Motor_PWMB, OUTPUT);
  pinMode(PIN_TRIGGER, OUTPUT);
  pinMode(PIN_ECHO, INPUT); 
  digitalWrite(PIN_Motor_STBY, HIGH);

  FastLED.addLeds<NEOPIXEL, PIN_RBGLED>(leds, NUM_LEDS);
  FastLED.setBrightness(20);

    // NEW
  String sendBuff;
  while(1) {
    if (Serial.available()) {
      char c = Serial.read();
      sendBuff += c;
      if (sendBuff.endsWith("START")) {
        tiempoInicio = millis();
        break;
        sendBuff = "";
      }
    }
  }

  xTaskCreate(
    TaskControl,        // Función de la tarea
    "Control",          // Nombre descriptivo
    100,                // Tamaño de pila 
    NULL,               // Parámetros
    3,                  // Prioridad
    &handleControl      // Handle
  );

  xTaskCreate(
    TaskUltrasonido,    // Función de la tarea
    "Ultrasonido",      // Nombre descriptivo
    100,                // Tamaño de pila 
    NULL,               // Parámetros
    1,                  // Prioridad
    NULL                // Handle
  );

  xTaskCreate(
    TaskPing,           // Función de la tarea
    "Ping",             // Nombre descriptivo
    100,                // Tamaño de pila 
    NULL,               // Parámetros
    2,                  // Prioridad
    &handleTick         // Handle
  );
}

void medicion() {  // Mide la distancia del sensor de ultrasonido a un objeto 
  // Pulse generation in trigger
  digitalWrite(PIN_TRIGGER, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIGGER, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIGGER, LOW); // Emisión de un pulso ultrasónico durante 10 microsegundos
  duration = pulseIn(PIN_ECHO, HIGH, 1500); // Medición de la duración desde que el pulso sale del Trigger y llega al Echo con timeout de 1,5ms (Solo interesa dist hasta 20cm)
  distance = duration * V_SOUND_AIR / 2.0f; // Medición de la distancia en función de la duración y la velocidad del sonido en el aire
}

void motores(int izq, int der) {
  if (izq >= 0) {
    digitalWrite(PIN_Motor_BIN_1, HIGH);
  } else {
    digitalWrite(PIN_Motor_BIN_1, LOW);
    izq = -izq;
  }
  if (izq > 255) izq = 255;
  analogWrite(PIN_Motor_PWMB, izq);

  if (der >= 0) {
    digitalWrite(PIN_Motor_AIN_1, HIGH);
  } else {
    digitalWrite(PIN_Motor_AIN_1, LOW);
    der = -der;
  }
  if (der > 255) der = 255;
  analogWrite(PIN_Motor_PWMA, der);
}

void TaskControl(void *pvParameters) {
  TickType_t xLastWakeTime = xTaskGetTickCount();

  while(1){
    int l = analogRead(PIN_ITR20001_LEFT)   - FONDO;
    int m = analogRead(PIN_ITR20001_MIDDLE) - FONDO;
    int r = analogRead(PIN_ITR20001_RIGHT)  - FONDO;
    if (l < 0) l = 0;
    if (m < 0) m = 0;
    if (r < 0) r = 0;

    int suma = l + m + r;
    totalCiclos++;

    if (suma > MIN_LINEA) {
      ciclosEnLinea++;
      // Solo se envía una vez, y únicamente si antes se mandó LINE_LOST
      if (lineaLostEnviado) {
        Serial.print("LINE_FOUND}");
        lineaLostEnviado = false;
      }
      estabaEnLinea = true;

      leds[0] = CRGB::Green;
      float error = (1000.0 * (r - l)) / suma;
      ultimoError = error;

      integral += error;
      float derivada = error - errorPrev;
      errorPrev = error;

      float correccion = KP * error + KI * integral + KD * derivada;
      motores(BASE + correccion, BASE - correccion);
    } else {
      leds[0] = CRGB::Red;
      integral = 0;

      // Solo se envía una vez al perder la línea tras haberla visto
      if (estabaEnLinea) {
        Serial.print("LINE_LOST}");
        estabaEnLinea = false;
        lineaLostEnviado = true;
      }

      if (ultimoError >= 0) {
        motores(BASE, -BASE);
      } else {
        motores(-BASE, BASE);
      }
    }
    FastLED.show();
    vTaskDelayUntil(&xLastWakeTime, 1);
  }
}


void TaskUltrasonido(void *pvParameters){
  TickType_t xLastWakeTime = xTaskGetTickCount();
  while(1){
    medicion();
    if(distance >= 5 && distance <= 8){
      float porcentajeLinea = 0.0f;
      if (totalCiclos > 0) {
        porcentajeLinea = (ciclosEnLinea * 100.0f) / totalCiclos;
      }

      unsigned long tiempoEncendido = millis() - tiempoInicio;
      motores(0, 0);  // En cuanto detecta un obstáculo a al menos 8cm frena

      Serial.print(F("OBSTACLE_DETECTED:"));
      Serial.print(distance, 1);
      Serial.print('}');

      Serial.print(F("END_LAP:"));
      Serial.print(tiempoEncendido);
      Serial.print('}');

      Serial.print(F("VISIBLE_LINE:"));
      Serial.print(porcentajeLinea, 1);
      Serial.print('}');

      vTaskSuspend(handleControl);
      vTaskSuspend(handleTick);
      vTaskSuspend(NULL); // Suspendo la propia tarea para salir de ella
    }
    vTaskDelayUntil(&xLastWakeTime, 2);
  }
}

void TaskPing(void *pvParameters) {
  TickType_t xLastWakeTime = xTaskGetTickCount();
  while (1) {
    unsigned long tiempoVuelta = millis() - tiempoInicio;
    Serial.print(F("PING:"));
    Serial.print(tiempoVuelta, 1);
    Serial.print('}');
    vTaskDelayUntil(&xLastWakeTime, 240);
  }
}


void loop() {

}
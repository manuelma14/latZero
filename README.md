# latZero: FollowLine & IoT
![C++](https://img.shields.io/badge/C%2B%2B-00599C?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![Arduino](https://img.shields.io/badge/Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)
![ESP32](https://img.shields.io/badge/ESP32-E7352C?style=for-the-badge&logo=espressif&logoColor=white)
![FreeRTOS](https://img.shields.io/badge/FreeRTOS-43B02A?style=for-the-badge&logo=clockify&logoColor=white)
![MQTT](https://img.shields.io/badge/MQTT-660066?style=for-the-badge&logo=mqtt&logoColor=white)
![JSON](https://img.shields.io/badge/JSON-EAB308?style=for-the-badge&logo=json&logoColor=white)
![Sensors](https://img.shields.io/badge/Sensors-IR%20%7C%20HC--SR04-5C6BC0?style=for-the-badge)
![Real-Time](https://img.shields.io/badge/System-Real--Time-00695C?style=for-the-badge)
![PID](https://img.shields.io/badge/Control-PID-6A1B9A?style=for-the-badge)
![Completed](https://img.shields.io/badge/Completed-2E7D32?style=for-the-badge&logo=checkmarx&logoColor=white)

## Autores

- **David de Pablo Corral** — <a href="https://github.com/davdepab"><img src="https://img.shields.io/badge/davdepab-4B0082?style=for-the-badge&logo=github&logoColor=white" align="absmiddle" height="24" alt="David" /></a> <a href="mailto:davdepab@gmail.com"><img src="https://img.shields.io/badge/davdepab@gmail.com-4B0082?style=for-the-badge&logo=gmail&logoColor=white" align="absmiddle" height="24" alt="Email David" /></a>
- **Manuel Martínez Arranz** — <a href="https://github.com/manuelma14"><img src="https://img.shields.io/badge/manuelma14-556B2F?style=for-the-badge&logo=github&logoColor=white" align="absmiddle" height="24" alt="Manu" /></a> <a href="mailto:manuelma.profesional@gmail.com"><img src="https://img.shields.io/badge/manuelma.profesional@gmail.com-556B2F?style=for-the-badge&logo=gmail&logoColor=white" align="absmiddle" height="24" alt="Email Manu" /></a>

## Introducción

Este vídeo muestra el robot **latZero** resolviendo el circuito del sigue-líneas. El proyecto combina dos placas con responsabilidades separadas:
- **Arduino UNO**: se encarga del control en tiempo real con **FreeRTOS** y el controlador **PID**.
- **ESP32**: conecta el robot a internet y publica el estado por **MQTT** en formato **JSON**.

[![latZero: FollowLine & IoT - YouTube](https://res.cloudinary.com/marcomontalbano/image/upload/v1797717975/video_to_markdown/images/youtube--xh-ZTtBHv_c-c05b58ac6eb4c4700831b2b3070cd403.jpg)](https://www.youtube.com/watch?v=xh-ZTtBHv_c "latZero: FollowLine & IoT - YouTube")

## Circuito 

![](https://github.com/rocapal/smart-robot-car-mujoco/blob/main/assets/media/previews/mujoco_render_match_real.png)

## Hardware y pines

La base del robot es un Elegoo Smart Car facilitado ya montado en la asignatura.

> [!NOTE]
> La plataforma se facilitó ya montada en la asignatura. El firmware de control, el PID con FreeRTOS y la telemetría MQTT son de desarrollo propio del equipo.

### Arduino UNO

El Arduino UNO controla el robot. Sigue la línea, mueve los motores, mide distancias y le cuenta al ESP32 lo que ocurre.

- **Sensor de ultrasonidos**: mide la distancia al obstáculo que tiene delante. Si el robot se acerca demasiado se detiene y avisa. También se usa para detectar la meta al final de la vuelta.
- **Sensores infrarrojos**: son tres, izquierdo, central y derecho. Leen el contraste entre la línea negra y el suelo. Con esas lecturas se calcula el error de posición que alimenta el control PID.
- **Motores**: dos motores DC controlados por PWM. El PID ajusta la velocidad de cada rueda para corregir la trayectoria. Si el robot pierde la línea, gira en el sitio para buscarla.
- **LED RGB (FastLED)**: indica el estado del robot con colores.
- **Comunicación serie**: es el enlace con el ESP32. Los mensajes viajan entre llaves, con el formato `PREFIJO:valor}`.
- **FreeRTOS**: reparte el trabajo en tareas con distintas prioridades.

### ESP32

El ESP32 hace de puerto entre el robot y la red. No interviene en el control del robot.

- **Configuración WiFi (eduroam)**: se conecta a la red con autenticación WPA2-Enterprise.
- **Comunicación serie**: comunica, recibe e interpreta los mensajes del Arduino.
- **MQTT**: publica en el broker los eventos del robot.

<img width="2688" height="1512" alt="pins" src="https://github.com/user-attachments/assets/26c2d6cd-75a7-4157-a187-b939342336d5" />


## Desarrollo

<img width="2688" height="1512" alt="intro" src="https://github.com/user-attachments/assets/e6e2a765-430a-407b-bd57-05521640bc36" />

### Tareas FreeRTOS (Arduino)

El Arduino ejecuta tres tareas. La de control tiene la prioridad más alta para que el seguimiento de la línea nunca se retrase.

| Tarea | Prioridad | Función |
|---|---|---|
| `TaskControl` | 3 (alta) | Lee los sensores IR, calcula el PID y mueve los motores |
| `TaskPing` | 2 (media) | Envía el tiempo de vuelta cada ~4 s |
| `TaskUltrasonido` | 1 (baja) | Mide la distancia y detecta obstáculos y meta |

```cpp
xTaskCreate(TaskControl,    "Control",     100, NULL, 3, &handleControl);
xTaskCreate(TaskUltrasonido,"Ultrasonido", 100, NULL, 1, NULL);
xTaskCreate(TaskPing,       "Ping",        100, NULL, 2, &handleTick);
```

### Motores y control PID

La función `motores(izq, der)` recibe la velocidad de cada rueda. El signo indica el sentido de giro y el valor absoluto se limita a 255 para el PWM.

```cpp
void motores(int izq, int der) {
  if (izq >= 0) digitalWrite(PIN_Motor_BIN_1, HIGH);
  else { digitalWrite(PIN_Motor_BIN_1, LOW); izq = -izq; }
  if (izq > 255) izq = 255;
  analogWrite(PIN_Motor_PWMB, izq);

  if (der >= 0) digitalWrite(PIN_Motor_AIN_1, HIGH);
  else { digitalWrite(PIN_Motor_AIN_1, LOW); der = -der; }
  if (der > 255) der = 255;
  analogWrite(PIN_Motor_PWMA, der);
}
```

`TaskControl` se ejecuta una vez por tick con `vTaskDelayUntil`. En cada ciclo hace lo siguiente:

1. Lee los tres sensores IR y resta el valor del fondo (`FONDO`), sin dejar que salga negativo.
2. Suma las lecturas. Si superan `MIN_LINEA`, el robot ve la línea.
3. **Con línea**: calcula el error como `1000*(r − l)/suma`, aplica el PID y ajusta las dos ruedas con la corrección (`BASE ± corrección`). El LED se pone verde.
4. **Sin línea**: el LED se pone rojo y el robot gira en el sitio hacia el lado del último error visto, hasta recuperar la línea.
5. Los eventos `LINE_LOST` y `LINE_FOUND` se envían una sola vez por cambio, no en cada ciclo.

```cpp
float error = (1000.0 * (r - l)) / suma;
integral += error;
float derivada = error - errorPrev;
errorPrev = error;
float correccion = KP * error + KI * integral + KD * derivada;
motores(BASE + correccion, BASE - correccion);
```

### Ping periódico

`TaskPing` envía el tiempo transcurrido desde el inicio de la vuelta cada 240 ticks. Con el tick real del UNO, de unos 15,6 ms, eso son unos 4 s. La tarea espera con `vTaskDelayUntil`, así que no hay espera activa.

```cpp
void TaskPing(void *pvParameters) {
  TickType_t xLastWakeTime = xTaskGetTickCount();
  while (1) {
    unsigned long tiempoVuelta = millis() - tiempoInicio;
    String ping = String("PING:") + tiempoVuelta + "}";
    Serial.print(ping);
    vTaskDelayUntil(&xLastWakeTime, 240);
  }
}
```

### Ultrasonidos: medición y fin de vuelta

#### Medición 

Se emite un pulso de 10 µs por el pin Trigger y se mide con `pulseIn` el tiempo que tarda el eco en volver. Se usa un timeout de 1,5 ms, porque solo interesan los objetos a menos de 20 cm. La distancia sale de multiplicar la duración por la velocidad del sonido y dividir entre 2 (ida y vuelta).

```cpp
void medicion() {
  digitalWrite(PIN_TRIGGER, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIGGER, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIGGER, LOW);
  duration = pulseIn(PIN_ECHO, HIGH, 1500);
  distance = duration * V_SOUND_AIR / 2.0f;
}
```

#### Tarea

`TaskUltrasonido` tiene la prioridad más baja. Llama a `medicion()` cada 2 ticks, unos 31 ms con el tick real del UNO. Si el objeto está entre 2 y 12 cm, el robot hace esto, en este orden:

1. Frena los motores con `motores(0, 0)`.
2. Calcula el porcentaje del recorrido en el que ha visto la línea: `ciclosEnLinea * 100 / totalCiclos`.
3. Envía por serie `OBSTACLE_DETECTED`, `END_LAP` con el tiempo total y `VISIBLE_LINE` con ese porcentaje.
4. Suspende las tareas de control y de ping y también a sí misma, así que el robot queda parado.

```cpp
void TaskUltrasonido(void *pvParameters){
  TickType_t xLastWakeTime = xTaskGetTickCount();
  while(1){
    medicion();
    if(distance >= 2 && distance <= 12){
      float porcentajeLinea = 0.0f;
      if (totalCiclos > 0) {
        porcentajeLinea = (ciclosEnLinea * 100.0f) / totalCiclos;
      }
      unsigned long tiempoEncendido = millis() - tiempoInicio;
      motores(0, 0);

      Serial.print(F("OBSTACLE_DETECTED:")); Serial.print(distance, 1); Serial.print('}');
      Serial.print(F("END_LAP:"));           Serial.print(tiempoEncendido); Serial.print('}');
      Serial.print(F("VISIBLE_LINE:"));      Serial.print(porcentajeLinea, 1); Serial.print('}');

      vTaskSuspend(handleControl);
      vTaskSuspend(handleTick);
      vTaskSuspend(NULL);
    }
    vTaskDelayUntil(&xLastWakeTime, 2);
  }
}
```

### Conexión WiFi (ESP32)

El ESP32 se conecta a eduroam con autenticación WPA2-Enterprise (PEAP). Al conectar, publica el mensaje `START_LAP` y envía `START` al Arduino por el puerto serie para que empiece la vuelta.

```cpp
WiFi.disconnect(true);
WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD);
while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
mqtt.connect();
pub.publish("{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"START_LAP\"}");
Serial2.print("START");
```

> [!IMPORTANT]
> Las credenciales de eduroam no se incluyen en el repositorio.

### MQTT

Se usa la librería Adafruit MQTT, con el broker de la asignatura y un topic propio del equipo.

```cpp
Adafruit_MQTT_Client mqtt(&espClient, "193.147.79.117", 21883);
Adafruit_MQTT_Publish pub(&mqtt, "/SETR/2026/4/");
```

### Máquina de estados del ESP32

El `loop()` del ESP32 reconecta a MQTT si hace falta y lee el puerto serie carácter a carácter. Acumula los caracteres en un buffer hasta que llega `}`, que marca el final del mensaje. Entonces identifica el tipo por su prefijo, construye el JSON y lo publica.

<img width="2688" height="1512" alt="maquina-estados" src="https://github.com/user-attachments/assets/8b95deb4-fc3b-433e-8955-1fcb6d960a41" />


```cpp
if (c == '}') {
  sendBuff.remove(sendBuff.length() - 1);
  if (sendBuff.startsWith("END_LAP:")) {
    String timeVal = sendBuff.substring(8);
    String msg = "{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"END_LAP\", \"time\": " + timeVal + "}";
    pub.publish(msg.c_str());
  }
  sendBuff = "";
}
```

### Flujo de ejecución

El flujo de ejecución queda entonces como se ve en el siguiente diagrama. Todo empieza en el **ESP32**, que intenta conectarse al WiFi y reintenta hasta lograrlo. Cuando hay conexión, avisa al **Arduino** con `START` y, a partir de ahí, el robot funciona solo. Enciende los motores y sigue la línea con el control PID. Si la pierde, la busca y la recupera. Cuando detecta un obstáculo frena y da la vuelta por terminada. Por último, envía el tiempo y el porcentaje de línea visible, que el ESP32 publica por MQTT.

<img width="2688" height="1512" alt="flujo" src="https://github.com/user-attachments/assets/8ae22325-f5d1-45b1-aa01-5af6ab4f245e" />


## Instalación y dependencias

### Entorno

- **Arduino IDE** para programar las dos placas.
- Placa del robot: **Elegoo Smart Robot Car** con un **Arduino UNO** y un **ESP32-CAM**.

### Librerías

| Placa | Librería | Uso |
|---|---|---|
| Arduino UNO | **FastLED** | Controla el LED RGB de la placa de expansión |
| Arduino UNO | **FreeRTOS** (`Arduino_FreeRTOS`) | Planificación de tareas con prioridades |
| ESP32 | **Adafruit MQTT Library** | Conexión y publicación en el broker MQTT |
| ESP32 | Paquete de placas **ESP32** (Espressif) | Soporte del ESP32 en el Arduino IDE |

### Configuración del ESP32 en el Arduino IDE

1. En *Preferencias* añade esta URL en **Additional Board Manager URLs**:

   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```

2. En **Boards Manager** instala el paquete **ESP32**.
3. Selecciona la placa **AI Thinker ESP32-CAM**.

### Interruptor S1 de la placa de expansión

> [!WARNING]
> Si el S1 está en la posición incorrecta, el programa no se carga en el Arduino o el ESP32 no recibe nada por serie. Comrpuebalo antes de buscar el fallo en el código.

El interruptor **S1** debe estar en la posición correcta según lo que hagas:

| Posición | Cuándo |
|---|---|
| `UPLOAD` | Para cargar el programa en el **Arduino** |
| `CAM` | Para que el Arduino y el ESP32 se comuniquen por serie durante la ejecución |

### Servidor MQTT

| Dato | Valor |
|---|---|
| Servidor | `193.147.79.117` |
| Puerto | `21883` |
| Topic | `/SETR/2026/4/` |

```console
mosquitto_sub -v -h 193.147.79.117 -p 21883 -t /SETR/2026/4/
```

### Problemas con el puerto USB (Linux)

> [!TIP]
> Si el ordenador no reconoce el puerto `ttyUSB0` ejecutar los siguientes comandos y reiniciar puede solucionar el problema:
> ```bash
> sudo systemctl stop brltty-udev.service
> sudo systemctl mask brltty-udev.service
> sudo systemctl stop brltty.service
> sudo systemctl disable brltty.service
> ```

## Resultados

### PID

#### Parámetros finales

| Parámetro | Valor | Descripción |
|---|---|---|
| `BASE` | 250 | Velocidad base de los motores (PWM, máximo 255) |
| `KP` | 0,155 | Ganancia proporcional: corrige según el error actual |
| `KI` | 0,001 | Ganancia integral: corrige el error acumulado |
| `KD` | 1,25 | Ganancia derivativa: amortigua los cambios bruscos del error |
| `FONDO` | 750 | Lectura del suelo blanco. Se resta a cada sensor, y lo que queda por debajo se descarta |
| `MIN_LINEA` | 30 | Suma mínima de los tres sensores para considerar que se ve la línea |

#### Resultados de la vuelta

| Resultado | Valor |
|---|---|
| Tiempo de la vuelta completa | **10,3 segundos** |
| Línea visible durante la vuelta | **≈ 90 %** |

### PD

#### Parámetros finales

| Parámetro | Valor | Descripción |
|---|---|---|
| `BASE` | 255 | Velocidad base de los motores (PWM, máximo 255) |
| `KP` | 0,15 | Ganancia proporcional: corrige según el error actual |
| `KI` | 0,0 | Ganancia integral: corrige el error acumulado |
| `KD` | 1,5 | Ganancia derivativa: amortigua los cambios bruscos del error |
| `FONDO` | 700 | Lectura del suelo blanco. Se resta a cada sensor, y lo que queda por debajo se descarta |
| `MIN_LINEA` | 100 | Suma mínima de los tres sensores para considerar que se ve la línea |

#### Resultados de la vuelta

| Resultado | Valor |
|---|---|
| Tiempo de la vuelta completa | **10,06 segundos** |
| Línea visible durante la vuelta | **≈91,1%** |



Con estos valores el robot completa el circuito sin salirse de la línea y a una velocidad cercana a la máxima de los motores. El tiempo queda muy por debajo del límite de 20 segundos que exige la práctica.

[![latZero: FollowLine & IoT - YouTube](https://res.cloudinary.com/marcomontalbano/image/upload/v1797717975/video_to_markdown/images/youtube--xh-ZTtBHv_c-c05b58ac6eb4c4700831b2b3070cd403.jpg)](https://www.youtube.com/watch?v=xh-ZTtBHv_c "latZero: FollowLine & IoT - YouTube")

## Conclusión

El proyecto **latZero: FollowLine & IoT** cumple los dos objetivos de la práctica. El robot sigue la línea de forma estable y a buena velocidad con un control PID, y a la vez comunica en tiempo real lo que ocurre durante la vuelta.

Repartir el trabajo entre dos placas fue una decisión clave. El Arduino UNO se dedica solo al control, con FreeRTOS y prioridades que garantizan que el seguimiento de la línea nunca se retrase. El ESP32 se encarga de la conexión a eduroam y de MQTT. Así, los fallos o retrasos de la red no afectan al comportamiento del robot.

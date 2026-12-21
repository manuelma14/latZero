#include <WiFi.h>
#include <Adafruit_MQTT.h>
#include <Adafruit_MQTT_Client.h>

#define EAP_ANONYMOUS_IDENTITY "20220719anonymous@urjc.es"
#define EAP_IDENTITY ""
#define EAP_PASSWORD ""
#define EAP_USERNAME "" // Same as EAP_IDENTITY

#define RXD2 33
#define TXD2 4

const char* ssid = "eduroam"; // eduroam SSID

WiFiClient espClient;
Adafruit_MQTT_Client mqtt(&espClient, "193.147.79.117", 21883);
Adafruit_MQTT_Publish pub(&mqtt, "/SETR/2026/4/");

String sendBuff;

void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, RXD2, TXD2);
  delay(10);
  Serial.print(F("Connecting to network: "));
  Serial.println(ssid);
  WiFi.disconnect(true); 

  WiFi.begin(ssid, WPA2_AUTH_PEAP, EAP_IDENTITY, EAP_USERNAME, EAP_PASSWORD); 

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(F("."));
  }
  Serial.println("");
  Serial.println(F("WiFi is connected!"));
  Serial.println(F("IP address set: "));
  Serial.println(WiFi.localIP()); //print LAN IP
  mqtt.connect();
  pub.publish("{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"START_LAP\"}");
  Serial2.print("START");
}

void loop() {
  if (!mqtt.connected()) { 
    mqtt.disconnect(); 
    delay(1000); 
    mqtt.connect(); 
  }
  if (WiFi.status() != WL_CONNECTED) { 
    WiFi.reconnect();
    delay(1000); 
    return; 
  }
  if (Serial2.available()) {

    char c = Serial2.read();
    sendBuff += c;
    
    if (c == '}')  {    
      sendBuff.remove(sendBuff.length() - 1);        
      if (sendBuff.startsWith("END_LAP:")) {
        String timeVal = sendBuff.substring(8); 
        String msg = "{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"END_LAP\", \"time\": " + timeVal + "}";
        pub.publish(msg.c_str());
      }
      else if (sendBuff.startsWith("OBSTACLE_DETECTED:")) {
        String distVal = sendBuff.substring(18); 
        String msg = "{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"OBSTACLE_DETECTED\", \"distance\": " + distVal + "}";
        pub.publish(msg.c_str());
      }
      else if (sendBuff == "LINE_LOST") {
        pub.publish("{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"LINE_LOST\"}");
      }
      else if (sendBuff == "LINE_FOUND") {
        pub.publish("{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"LINE_FOUND\"}");
      }
      else if (sendBuff.startsWith("PING:")) {
        String timeVal = sendBuff.substring(5); 
        String msg = "{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"PING\", \"time\": " + timeVal + "}";
        pub.publish(msg.c_str());
      }
      else if (sendBuff.startsWith("VISIBLE_LINE:")) {
        String lineVal = sendBuff.substring(13); 
        String msg = "{\"team_name\": \"latZero\", \"id\": \"4\", \"action\": \"VISIBLE_LINE\", \"value\": " + lineVal + "}";
        pub.publish(msg.c_str());
      }

      sendBuff = ""; // Vaciamos el buffer para el siguiente mensaje
    } 
  }
}
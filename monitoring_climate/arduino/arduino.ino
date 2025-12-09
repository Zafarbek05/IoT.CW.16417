#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define DHTPIN 7
#define DHTTYPE DHT11
#define PIR_PIN 2
#define RELAY_PIN 4
#define LED_PIN 5
#define LDR_PIN A0

DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2); 

// calculation constants
long lastDataSendTime = 0;
const int sendInterval = 5000;
int currentRelayPinState = LOW;
int currentLightLevel = 0;

String serialCommand = "";
bool newCommandReceived = false;

// actuator control logic
void executeCommand(String command){
    if(command.startsWith("RELAY:")){
        if(command.endsWith("ON")){
            digitalWrite(RELAY_PIN, HIGH);
            currentRelayPinState = HIGH;
        }else if(command.endsWith("OFF")){
            digitalWrite(RELAY_PIN, LOW);
            currentRelayPinState = LOW;
        }
    }else if(command.startsWith("LED:")){
        int brightness = command.substring(4).toInt(); 
        analogWrite(LED_PIN, brightness);
        currentLightLevel = brightness;
    }
}

void setup(){
    Serial.begin(115200); 
    dht.begin();
    lcd.init();
    lcd.backlight();
    lcd.print("System Initializing");

    pinMode(PIR_PIN, INPUT);
    pinMode(RELAY_PIN, OUTPUT);
    pinMode(LED_PIN, OUTPUT);

    digitalWrite(RELAY_PIN, LOW);
    analogWrite(LED_PIN, 0);

    currentRelayPinState = LOW; 
    currentLightLevel = 0;

    delay(2000);
    lcd.clear();
}

void loop(){
    while(Serial.available()){
        char inChar = (char)Serial.read();
        if(inChar == '\n'){
            newCommandReceived = true;
            break; 
        }
        serialCommand += inChar;
    }

    if(newCommandReceived){
        executeCommand(serialCommand);
        serialCommand = ""; 
        newCommandReceived = false;
    }

    float h = dht.readHumidity();
    float t = dht.readTemperature();
    int lightValue = analogRead(LDR_PIN);
    int pirState = digitalRead(PIR_PIN);

    if(!isnan(t) && !isnan(h)){
        lcd.setCursor(0, 0);
        lcd.print("T:"); lcd.print(t, 1); lcd.print(" C H:"); lcd.print(h, 1); lcd.print("%");
    }else{
        lcd.setCursor(0, 0);
        lcd.print("DHT Read Failed!");
    }
    lcd.setCursor(0, 1);
    lcd.print("L:"); lcd.print(lightValue); 
    lcd.print(" R:"); lcd.print(currentRelayPinState == HIGH ? "ON" : "OFF");

    if(millis() - lastDataSendTime > sendInterval){
        if(!isnan(t)){
            String dataToSend = "T:" + String(t, 1) + 
            ",H:" + String(h, 1) + 
            ",L:" + String(lightValue) + 
            ",PIR:" + String(pirState) + 
            ",RLY_ST:" + (currentRelayPinState == HIGH ? "ON" : "OFF") +
            ",LED_LVL:" + String(currentLightLevel);
            Serial.println(dataToSend);
        }
        lastDataSendTime = millis();
    }
}
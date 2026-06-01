#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ================== WIFI ==================
const char* ssid = "vishnu";
const char* password = "12345678";

// ================== LCD ===================
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ================== PINS ==================
#define TRIG_PIN 5
#define ECHO_PIN 18

#define GAS_PIN 34

#define FLOW_PIN 27

// ================== THRESHOLDS ==================
const float FLOOD_LEVEL = 10.0;      // cm
const float BLOCK_LEVEL = 20.0;      // cm

const float LOW_FLOW = 0.5;          // L/min

const int GAS_THRESHOLD = 2500;

// ================== VARIABLES ==================
volatile uint32_t pulseCount = 0;

float distanceCM = 0;
float flowRate = 0;
int gasValue = 0;

String statusText = "NORMAL";

WebServer server(80);

unsigned long previousMillis = 0;

// ==================================================

void IRAM_ATTR pulseCounter()
{
    pulseCount++;
}

// ==================================================

float getDistance()
{
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);

    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);

    digitalWrite(TRIG_PIN, LOW);

    long duration = pulseIn(ECHO_PIN, HIGH, 30000);

    if(duration == 0)
    {
        return 200;
    }

    return duration * 0.0343 / 2.0;
}

// ==================================================

void handleRoot()
{
    String page = R"rawliteral(

<!DOCTYPE html>
<html>

<head>

<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">

<title>DrainSafe Sentinel</title>

<meta http-equiv="refresh" content="2">

<style>

*{
margin:0;
padding:0;
box-sizing:border-box;
font-family:'Segoe UI',sans-serif;
}

body{
background:#0f172a;
color:white;
padding:20px;
}

.header{
text-align:center;
margin-bottom:30px;
}

.header h1{
font-size:40px;
color:#38bdf8;
}

.header p{
color:#94a3b8;
}

.grid{
display:grid;
grid-template-columns:repeat(auto-fit,minmax(250px,1fr));
gap:20px;
}

.card{
background:#1e293b;
padding:25px;
border-radius:20px;
box-shadow:0px 5px 15px rgba(0,0,0,0.4);
text-align:center;
}

.card h2{
margin-bottom:10px;
color:#94a3b8;
}

.value{
font-size:40px;
font-weight:bold;
color:#38bdf8;
}

.status{
margin-top:30px;
padding:20px;
border-radius:15px;
font-size:30px;
font-weight:bold;
text-align:center;
}

.normal{
background:#16a34a;
}

.warning{
background:#dc2626;
}

.footer{
margin-top:30px;
text-align:center;
color:#94a3b8;
}

</style>

</head>

<body>

<div class="header">
<h1>🌊 DrainSafe Sentinel</h1>
<p>AI Powered Smart Drainage Monitoring System</p>
</div>

<div class="grid">

<div class="card">
<h2>Water Distance</h2>
<div class="value">DISTANCE cm</div>
</div>

<div class="card">
<h2>Gas Sensor</h2>
<div class="value">GAS</div>
</div>

<div class="card">
<h2>Flow Rate</h2>
<div class="value">FLOW L/min</div>
</div>

<div class="card">
<h2>Flood Risk</h2>
<div class="value">FLOODRISK</div>
</div>

<div class="card">
<h2>Gas Safety</h2>
<div class="value">GASSAFETY</div>
</div>

<div class="card">
<h2>Drain Status</h2>
<div class="value">DRAINSTATUS</div>
</div>

</div>

STATUSBOX

<div class="footer">
DrainSafe Sentinel © Smart City Solution
</div>

</body>
</html>

)rawliteral";

    page.replace("DISTANCE", String(distanceCM,1));
    page.replace("GAS", String(gasValue));
    page.replace("FLOW", String(flowRate,1));

    String floodRisk="LOW";

    if(distanceCM < 30)
        floodRisk="MEDIUM";

    if(distanceCM < 10)
        floodRisk="HIGH";

    page.replace("FLOODRISK", floodRisk);

    String gasSafety="SAFE";

    if(gasValue > GAS_THRESHOLD)
        gasSafety="DANGER";

    page.replace("GASSAFETY", gasSafety);

    String drainStatus="NORMAL";

    if(distanceCM < BLOCK_LEVEL &&
       flowRate < LOW_FLOW)
    {
        drainStatus="BLOCKED";
    }

    page.replace("DRAINSTATUS", drainStatus);

    String statusBox;

    if(statusText=="NORMAL")
    {
        statusBox=
        "<div class='status normal'>✅ NORMAL</div>";
    }
    else
    {
        statusBox=
        "<div class='status warning'>⚠ " +
        statusText +
        "</div>";
    }

    page.replace("STATUSBOX",statusBox);

    server.send(200,"text/html",page);
}
// ==================================================

void setup()
{
    Serial.begin(115200);

    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);

    pinMode(FLOW_PIN, INPUT_PULLUP);

    attachInterrupt(
        digitalPinToInterrupt(FLOW_PIN),
        pulseCounter,
        FALLING);

    Wire.begin(21,22);

    lcd.init();
    lcd.backlight();

    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("DrainSafe");

    lcd.setCursor(0,1);
    lcd.print("Starting");
    delay(2000);

    WiFi.begin(ssid, password);

    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Connecting");

    while(WiFi.status() != WL_CONNECTED)
    {
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("WiFi Connected");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("WiFi Connected");

    delay(2000);
    server.on("/", handleRoot);

    server.on("/data", []()
    {
        String json = "{";

        json += "\"distance\":";
        json += String(distanceCM);
        json += ",";

        json += "\"gas\":";
        json += String(gasValue);
        json += ",";

        json += "\"flow\":";
        json += String(flowRate);
        json += ",";

        json += "\"status\":\"";
        json += statusText;
        json += "\"";

        json += "}";

        server.send(200,"application/json",json);
    });


    server.begin();

    lcd.clear();
    
}

// ==================================================

void loop()
{
    server.handleClient();

    if(millis() - previousMillis >= 1000)
    {
        previousMillis = millis();

        distanceCM = getDistance();

        gasValue = analogRead(GAS_PIN);

        flowRate = (pulseCount / 7.5);
        pulseCount = 0;

        statusText = "NORMAL";

        // Flood Detection
        if(distanceCM < FLOOD_LEVEL)
        {
            statusText = "FLOOD ALERT";
        }

        // Blockage Detection
        else if(distanceCM < BLOCK_LEVEL &&
                flowRate < LOW_FLOW)
        {
            statusText = "BLOCKAGE";
        }

        // Gas Alert
        else if(gasValue > GAS_THRESHOLD)
        {
            statusText = "GAS ALERT";
        }

        Serial.println("-------------------");

        Serial.print("Distance : ");
        Serial.println(distanceCM);

        Serial.print("Gas : ");
        Serial.println(gasValue);

        Serial.print("Flow : ");
        Serial.println(flowRate);

        Serial.print("Status : ");
        Serial.println(statusText);

        // LCD PAGE 1
        lcd.clear();

        lcd.setCursor(0,0);
        lcd.print("W:");
        lcd.print(distanceCM,0);

        lcd.print("cm");

        lcd.setCursor(0,1);
        lcd.print(statusText);

        delay(500);

        // LCD PAGE 2
        lcd.clear();

        lcd.setCursor(0,0);
        lcd.print("Gas:");
        lcd.print(gasValue);

        lcd.setCursor(0,1);
        lcd.print("Flow:");
        lcd.print(flowRate,1);

        delay(500);
    }
}
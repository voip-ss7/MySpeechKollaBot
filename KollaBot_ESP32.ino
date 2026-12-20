#include <WiFi.h>
#include <WebServer.h>

// ---- Wi-Fi --------------------------------------------------------------
const char* ssid     = "SSID";
const char* password = "PASS";

WebServer server(80);

// ---- Motor pins ---------------------------------------------------------
// Motor A (OUT1/OUT2)
const int motor1Pin1 = 27;
const int motor1Pin2 = 26;
const int enable1Pin = 14;   // ENA (only used when the ENA jumper is removed)

// Motor B (OUT3/OUT4)
const int motor2Pin1 = 33;
const int motor2Pin2 = 25;
const int enable2Pin = 32;   // ENB (only used when the ENB jumper is removed)

// ---- PWM - Control the speed of the wheels
const int freq = 30000;
const int resolution = 8;
int dutyCycle = 200;         // default speed: robot moves without touching the slider

// ---- Failsafe 
const unsigned long FAILSAFE_MS = 1000;
unsigned long lastCmdTime = 0;
bool moving = false;

// Prototypes for motor directions
enum Dir { FWD, BACK, OFF };

void setMotors(int a1, int a2, int b1, int b2) {
  digitalWrite(motor1Pin1, a1);
  digitalWrite(motor1Pin2, a2);
  digitalWrite(motor2Pin1, b1);
  digitalWrite(motor2Pin2, b2);
}

void stopMotors() {
  setMotors(LOW, LOW, LOW, LOW);
  moving = false;
}

// ---- One helper per side: FWD, BACK or OFF ------------------------------
// Left side  = motor A = OUT1/OUT2 (GPIO 27, 26)
// Right side = motor B = OUT3/OUT4 (GPIO 33, 25)
void leftSide(Dir d) {
  digitalWrite(motor1Pin1, d == BACK ? HIGH : LOW);
  digitalWrite(motor1Pin2, d == FWD  ? HIGH : LOW);
}

void rightSide(Dir d) {
  digitalWrite(motor2Pin1, d == BACK ? HIGH : LOW);
  digitalWrite(motor2Pin2, d == FWD  ? HIGH : LOW);
}

// Short pause when a side flips direction: avoids a current spike
// that can brown out (reset) the ESP32
String lastDir = "stop";
void changeTo(const String& dir) {
  if (lastDir == dir) return;          // heartbeat repeat: nothing changes
  Serial.println("Command: " + dir);
  if (lastDir != "stop") {
    leftSide(OFF);
    rightSide(OFF);
    delay(50);
  }
  lastDir = dir;
}

// Called at the start of every command handler
void commandReceived() {
  lastCmdTime = millis();
  server.sendHeader("Access-Control-Allow-Origin", "*");  // allow the laptop page
}

void reply() {
  server.send(200, "text/plain", "OK");
}

// ---- Built-in test page (manual control from any browser) ---------------
void handleRoot() {
  const char html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <link rel="icon" href="data:,">
  <style>
    html { font-family: Helvetica; text-align: center; }
    .button { user-select: none; background-color: #4CAF50; border: none; color: white;
              padding: 12px 28px; font-size: 26px; margin: 1px; cursor: pointer; }
    .button2 { background-color: #555555; }
  </style>
  <script>
    // Resend the current command every 300 ms so the ESP32 failsafe doesn't stop us
    let cmd = 'stop';
    function go(c) { cmd = c; fetch('/' + c); }
    setInterval(() => { if (cmd !== 'stop') fetch('/' + cmd); }, 300);

    function updateMotorSpeed(pos) {
      document.getElementById('motorSpeed').innerHTML = pos;
      fetch('/speed?value=' + pos);
    }
  </script>
</head>
<body>
  <h1>ESP32 Motor Control</h1>
  <p><button class="button" onclick="go('forward')">FORWARD</button></p>
  <p>
    <button class="button" onclick="go('left')">LEFT</button>
    <button class="button button2" onclick="go('stop')">STOP</button>
    <button class="button" onclick="go('right')">RIGHT</button>
  </p>
  <p><button class="button" onclick="go('reverse')">REVERSE</button></p>
  <p>Motor Speed: <span id="motorSpeed">75</span></p>
  <input type="range" min="0" max="100" step="25" value="75"
         oninput="updateMotorSpeed(this.value)"/>
</body>
</html>)rawliteral";
  server.send(200, "text/html", html);
}

// ---- Direction handlers -------------------------------------------------
void handleForward() {
  commandReceived();
  changeTo("forward");
  leftSide(FWD);
  rightSide(FWD);
  moving = true;
  reply();
}

void handleReverse() {
  commandReceived();
  changeTo("reverse");
  leftSide(BACK);
  rightSide(BACK);
  moving = true;
  reply();
}

// Pivot turn: sides spin in opposite directions, car rotates on the spot
void handleLeft() {
  commandReceived();
  changeTo("left");
  leftSide(BACK);
  rightSide(FWD);
  moving = true;
  reply();
}

void handleRight() {
  commandReceived();
  changeTo("right");
  leftSide(FWD);
  rightSide(BACK);
  moving = true;
  reply();
}

void handleStop() {
  commandReceived();
  changeTo("stop");
  stopMotors();
  reply();
}

void handleSpeed() {
  commandReceived();
  if (server.hasArg("value")) {
    int value = server.arg("value").toInt();
    dutyCycle = (value == 0) ? 0 : map(value, 25, 100, 200, 255);
    ledcWrite(enable1Pin, dutyCycle);
    ledcWrite(enable2Pin, dutyCycle);
    Serial.println("Speed " + String(value) + "% -> duty " + String(dutyCycle));
  }
  reply();
}

// -------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);

  pinMode(motor1Pin1, OUTPUT);
  pinMode(motor1Pin2, OUTPUT);
  pinMode(motor2Pin1, OUTPUT);
  pinMode(motor2Pin2, OUTPUT);
  stopMotors();

  ledcAttach(enable1Pin, freq, resolution);
  ledcAttach(enable2Pin, freq, resolution);
  ledcWrite(enable1Pin, dutyCycle);   // start with a usable speed, not 0
  ledcWrite(enable2Pin, dutyCycle);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);               // lower latency for commands
  WiFi.begin(ssid, password);
  Serial.print("Connecting to ");
  Serial.println(ssid);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected. IP address: ");
  Serial.println(WiFi.localIP());

  server.on("/", handleRoot);
  server.on("/forward", handleForward);
  server.on("/reverse", handleReverse);
  server.on("/left", handleLeft);
  server.on("/right", handleRight);
  server.on("/stop", handleStop);
  server.on("/speed", handleSpeed);
  server.begin();
}

void loop() {
  server.handleClient();

  // Failsafe: no command for FAILSAFE_MS -> stop
  if (moving && millis() - lastCmdTime > FAILSAFE_MS) {
    Serial.println("Failsafe: no command received, stopping");
    stopMotors();
    lastDir = "stop";
  }
}

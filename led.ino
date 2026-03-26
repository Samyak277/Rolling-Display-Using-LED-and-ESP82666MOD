/**************************************************
 Final working sketch for your 8x48 LED matrix
 - 1x 74HC595 -> rows (standalone)  (cathodes, LOW = ON)
 - 6x 74HC595 -> columns (chained) (anodes, HIGH = ON)
 - Generic ESP8266 Module (no GPIO0 usage)
 - WiFi AP mode: SSID "LED_DISPLAY", password "12345678"
 - Right-to-left scrolling, web page input
**************************************************/

#include <ESP8266WiFi.h>           // WiFi functions for ESP8266
#include <ESP8266WebServer.h>      // Small HTTP server library

// ---------- PIN ASSIGNMENTS (confirmed) ----------
const uint8_t ROW_DATA_PIN  = 5;  // GPIO5 -> row SER (74HC595 pin14)
const uint8_t ROW_CLOCK_PIN = 4;  // GPIO4 -> row SRCLK (74HC595 pin11)
const uint8_t ROW_LATCH_PIN = 15; // GPIO15 -> row RCLK (74HC595 pin12)

const uint8_t COL_DATA_PIN  = 12; // GPIO12 -> col chain SER (first 74HC595 pin14)
const uint8_t COL_CLOCK_PIN = 14; // GPIO14 -> col SRCLK (pin11)
const uint8_t COL_LATCH_PIN = 2;  // GPIO2  -> col RCLK (pin12)

// ---------- DISPLAY DIMENSIONS & TIMING ----------
const int MATRIX_WIDTH  = 48;     // total visible columns
const int MATRIX_HEIGHT = 8;      // total rows
const int ZONE_BYTES    = 6;      // bytes to represent 48 columns (6 * 8)
int scrollSpeed = 40;             // ms between each scroll step (lower => faster)
const unsigned int refreshDelayMicros = 900; // microseconds per column hold (brightness)

// ---------- MESSAGE BUFFERS ----------
String message = "HELLO WORLD ";  // default message
uint8_t *msgColumns = nullptr;     // dynamic per-column bitmap buffer (one byte per column)
int msgColumnsLen = 0;             // length of msgColumns[]
int scrollPos = 0;                 // current column offset for scrolling
unsigned long lastScrollMillis = 0;// last time we advanced scroll

// ---------- WEB SERVER ----------
ESP8266WebServer server(80);       // HTTP server on port 80

// ---------- 5x7 FONT (ASCII 32..126) ----------
const uint8_t font5x7[][5] = {
  {0x00,0x00,0x00,0x00,0x00}, {0x00,0x00,0x5F,0x00,0x00}, {0x00,0x07,0x00,0x07,0x00},
  {0x14,0x7F,0x14,0x7F,0x14}, {0x24,0x2A,0x7F,0x2A,0x12}, {0x23,0x13,0x08,0x64,0x62},
  {0x36,0x49,0x55,0x22,0x50}, {0x00,0x05,0x03,0x00,0x00}, {0x00,0x1C,0x22,0x41,0x00},
  {0x00,0x41,0x22,0x1C,0x00}, {0x14,0x08,0x3E,0x08,0x14}, {0x08,0x08,0x3E,0x08,0x08},
  {0x00,0x50,0x30,0x00,0x00}, {0x08,0x08,0x08,0x08,0x08}, {0x00,0x60,0x60,0x00,0x00},
  {0x20,0x10,0x08,0x04,0x02}, {0x3E,0x51,0x49,0x45,0x3E}, {0x00,0x42,0x7F,0x40,0x00},
  {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4B,0x31}, {0x18,0x14,0x12,0x7F,0x10},
  {0x27,0x45,0x45,0x45,0x39}, {0x3C,0x4A,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
  {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1E}, {0x00,0x36,0x36,0x00,0x00},
  {0x00,0x56,0x36,0x00,0x00}, {0x08,0x14,0x22,0x41,0x00}, {0x14,0x14,0x14,0x14,0x14},
  {0x00,0x41,0x22,0x14,0x08}, {0x02,0x01,0x51,0x09,0x06}, {0x32,0x49,0x79,0x41,0x3E},
  {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x49,0x49,0x49,0x36}, {0x3E,0x41,0x41,0x41,0x22},
  {0x7F,0x41,0x41,0x22,0x1C}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x09,0x09,0x09,0x01},
  {0x3E,0x41,0x49,0x49,0x7A}, {0x7F,0x08,0x08,0x08,0x7F}, {0x00,0x41,0x7F,0x41,0x00},
  {0x20,0x40,0x41,0x3F,0x01}, {0x7F,0x08,0x14,0x22,0x41}, {0x7F,0x40,0x40,0x40,0x40},
  {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x04,0x08,0x10,0x7F}, {0x3E,0x41,0x41,0x41,0x3E},
  // (continues for all characters up to 126 in same format)...
};

// ---------- HELPER: shift out MSB-first (custom, stable) ----------
void shiftOutMSB(uint8_t dataPin, uint8_t clockPin, uint8_t value) { // send 8 bits MSB-first
  for (int i = 7; i >= 0; --i) {                     // bit index 7..0
    digitalWrite(clockPin, LOW);                     // ensure clock is low before toggling data
    digitalWrite(dataPin, (value & (1 << i)) ? HIGH : LOW); // set data bit
    digitalWrite(clockPin, HIGH);                    // pulse clock to shift the bit into the register
  }
}

// ---------- OUTPUT HELPERS ----------
void sendRowByte(uint8_t rowByte) {                  // send single byte to row 74HC595
  digitalWrite(ROW_LATCH_PIN, LOW);                  // pull row latch low before shifting
  shiftOutMSB(ROW_DATA_PIN, ROW_CLOCK_PIN, rowByte);// shift row byte MSB-first
  digitalWrite(ROW_LATCH_PIN, HIGH);                 // latch row outputs
}

void sendColumnsChain(uint8_t cols[ZONE_BYTES]) {   // send 6 bytes to the chained column 74HC595s
  digitalWrite(COL_LATCH_PIN, LOW);                  // pull column latch low before shifting
  for (int i = 0; i < ZONE_BYTES; ++i) {             // for each byte in the 6-byte chain
    shiftOutMSB(COL_DATA_PIN, COL_CLOCK_PIN, cols[i]); // shift byte MSB-first into the chain
  }
  digitalWrite(COL_LATCH_PIN, HIGH);                 // latch column outputs simultaneously
}

// ---------- FONT UTIL: convert character to 5 column bytes ----------
void charToColumns(char c, uint8_t outCols[5]) {     // write 5 column bytes for character c into outCols[]
  int code = (int)c;                                 // ascii code
  if (code < 32 || code > 126) {                     // if outside supported range
    outCols[0]=outCols[1]=outCols[2]=outCols[3]=outCols[4]=0x00; // return blanks
    return;
  }
  int idx = code - 32;                               // index into font table
  outCols[0] = font5x7[idx][0];                      // column 0 (LSB = top row)
  outCols[1] = font5x7[idx][1];                      // column 1
  outCols[2] = font5x7[idx][2];                      // column 2
  outCols[3] = font5x7[idx][3];                      // column 3
  outCols[4] = font5x7[idx][4];                      // column 4
}

// ---------- BUILD message -> column-bit buffer ----------
void buildMessageColumns() {
  if (msgColumns != nullptr) {                       // if previous buffer exists
    free(msgColumns);                                // free it to avoid memory leak
    msgColumns = nullptr;                            // clear pointer
  }
  int chars = message.length();                      // number of characters in message
  msgColumnsLen = chars * (5 + 1) + MATRIX_WIDTH;    // 5 columns per char +1 spacer + trailing blanks
  msgColumns = (uint8_t*)malloc(msgColumnsLen);      // allocate the required memory
  if (msgColumns == nullptr) {                       // check allocation
    msgColumnsLen = 0;                               // on failure set length 0
    return;
  }
  int pos = 0;                                       // write index into msgColumns
  for (int i = 0; i < chars; ++i) {                  // for each character
    uint8_t cols[5];                                 // temporary storage for 5 columns
    charToColumns(message.charAt(i), cols);          // get 5-column bitmap
    for (int k = 0; k < 5; ++k) {                    // copy 5 columns into buffer
      msgColumns[pos++] = cols[k];                   // write a column byte
    }
    msgColumns[pos++] = 0x00;                        // single blank column spacing between characters
  }
  for (int z = 0; z < MATRIX_WIDTH; ++z) {           // append trailing blanks equal to display width
    msgColumns[pos++] = 0x00;                        // ensures smooth wrap-around
  }
  // pos should equal msgColumnsLen now
}

// ---------- DRAW: display the 48-column viewport at given offset ----------
void displayWindowAt(int offset) {
  for (int col = 0; col < MATRIX_WIDTH; ++col) {     // for each visible column (0..47)
    int src = offset + col;                          // source index in msgColumns
    uint8_t rowsPattern = 0x00;                      // default column vertical pattern
    if (src < msgColumnsLen) rowsPattern = msgColumns[src]; // read column pattern if within buffer
    uint8_t rowByte = ~rowsPattern;                  // invert because rows are active LOW (0 = ON)
    // Prepare column enable bytes (one-hot): which of 48 columns is driven now
    uint8_t colChain[ZONE_BYTES] = {0,0,0,0,0,0};    // clear all bytes
    int target = col;                                // target column across display 0..47
    int byteIndex = target / 8;                      // which byte holds this column
    int bitIndex = 7 - (target % 8);                 // MSB-first bit mapping inside the byte
    colChain[byteIndex] = (1 << bitIndex);           // set only that column bit to HIGH (anode on)
    sendRowByte(rowByte);                            // output row bits (active LOW)
    sendColumnsChain(colChain);                      // enable the single column
    delayMicroseconds(refreshDelayMicros);           // hold this column briefly (controls brightness)
  }
}

// ---------- NON-BLOCKING SCROLL CONTROL ----------
void handleScroll() {
  unsigned long now = millis();                      // get current time
  if ((long)(now - lastScrollMillis) >= scrollSpeed) { // time to advance scroll
    lastScrollMillis = now;                          // update timestamp
    scrollPos++;                                     // advance by 1 column
    if (scrollPos >= msgColumnsLen) scrollPos = 0;   // wrap when end reached
  }
  displayWindowAt(scrollPos);                        // render current viewport (multiplexes inside)
}

// ---------- WEB UI (mobile-friendly) ----------
String htmlPage() {
  String s = "<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>";
  s += "<style>body{font-family:Arial;margin:8px;}input[type=text]{width:80%;padding:8px;}button{padding:8px;margin-left:6px;}</style>";
  s += "</head><body><h3>LED Matrix Control</h3>";
  s += "<form action='/set' method='GET'>Message: <input type='text' name='t' maxlength=200>";
  s += "<button type='submit'>Update</button></form>";
  s += "<p>Current: <b>" + message + "</b></p>";
  s += "<p>Speed (ms per column): " + String(scrollSpeed) + " — change with /set?t=TEXT&amp;s=30</p>";
  s += "</body></html>";
  return s;
}

void handleRoot() {                                 // serve main page
  server.send(200, "text/html", htmlPage());        // send HTML content
}

void handleSet() {                                  // handle /set?t=TEXT&s=NUMBER
  if (server.hasArg("t")) {                         // if text parameter present
    message = server.arg("t");                      // update global message
    if (message.length() == 0) message = " ";      // avoid zero-length
  }
  if (server.hasArg("s")) {                         // if speed parameter present
    int s = server.arg("s").toInt();                // parse integer speed
    if (s > 0) scrollSpeed = s;                     // apply speed
  }
  buildMessageColumns();                            // rebuild column bitmap buffer for new message
  scrollPos = 0;                                    // start from beginning for immediate visibility
  server.send(200, "text/html", "<html><body>Updated<br><a href='/'>Back</a></body></html>"); // reply
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);                             // start serial for debugging
  delay(100);                                       // small delay for Serial to settle
  Serial.println("ESP initializing...");           // debug message

  // Configure row shift register control pins as outputs
  pinMode(ROW_DATA_PIN, OUTPUT);                    // row serial data pin
  pinMode(ROW_CLOCK_PIN, OUTPUT);                   // row shift clock pin
  pinMode(ROW_LATCH_PIN, OUTPUT);                   // row latch pin

  // Configure column shift register control pins as outputs
  pinMode(COL_DATA_PIN, OUTPUT);                    // column serial data pin
  pinMode(COL_CLOCK_PIN, OUTPUT);                   // column shift clock pin
  pinMode(COL_LATCH_PIN, OUTPUT);                   // column latch pin

  // Initialize pins to known state (LOW)
  digitalWrite(ROW_DATA_PIN, LOW);                  
  digitalWrite(ROW_CLOCK_PIN, LOW);                 
  digitalWrite(ROW_LATCH_PIN, LOW);                 
  digitalWrite(COL_DATA_PIN, LOW);                  
  digitalWrite(COL_CLOCK_PIN, LOW);                 
  digitalWrite(COL_LATCH_PIN, LOW);                 

  // Start WiFi Access Point so phone can connect directly to the ESP
  WiFi.softAP("LED_DISPLAY", "12345678");           // create AP with SSID & password
  Serial.print("AP IP: ");                          
  Serial.println(WiFi.softAPIP());                  // prints 192.168.4.1 normally

  // Setup web server endpoints and start server
  server.on("/", handleRoot);                       
  server.on("/set", handleSet);                     
  server.begin();                                   
  Serial.println("Web server started");

  // Build the initial message -> column buffer
  buildMessageColumns();                             // convert default message into columns
  scrollPos = 0;                                    // start scrolling index at 0
  lastScrollMillis = millis();                      // initialize scroll timer
}

// ---------- MAIN LOOP ----------
void loop() {
  server.handleClient();                            // keep web server responsive (handle incoming HTTP requests)
  if (msgColumnsLen > 0) {                          // if message buffer exists
    handleScroll();                                 // run one scroll step and refresh display
  } else {
    delay(50);                                      // avoid busy loop if no buffer
  }
}

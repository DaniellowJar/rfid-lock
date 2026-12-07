// Arduino Mega + RC522 + MAX7219 8x8 + servo SG90 + buzzer + 2 LED + klávesnice 4x4 (S1-S16) + enkodér KY-040
// Arduino pošle po USB UID karty a stisknuté klávesy,
// webová stránka odpoví: PIN / NEW / ADD / REG / OK / DENY / WIPE / IDLE
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>
#include <EEPROM.h>

// Klávesnici, enkodér a vánoční téma zapíná webová stránka (CFG:xxx)
bool keypadOn = true, encoderOn = true, christmasTheme = true;

const byte ENC_CLK = 2, ENC_DT = 3, ENC_SW = 4;
volatile int encSteps = 0;               // plní přerušení
byte encValue = 0;                       // vybrané číslo 0-99
bool showNumber = false;
unsigned long lastTurn = 0;

const byte RFID_SS = 53, RFID_RST = 5;
const byte MX_DIN = 22, MX_CS = 23, MX_CLK = 24;
const byte BUZZER = 6, LED_GREEN = 30, LED_RED = 31;
const byte TAMPER_PIN = A0;              // smyčka: A0 -> drát podél kabelů -> GND
const int TAMPER_ADDR = 0;               // EEPROM: alarm přežije vypnutí
const byte TAMPER_FLAG = 0xA5;
const byte SERVO_PIN = 9;
const int ZAVRENO = 0, OTEVRENO = 90;    // úhly serva ve stupních

const byte ROWS[4] = {32, 33, 34, 35};   // R1-R4
const byte COLS[4] = {36, 37, 38, 39};   // C1-C4
const byte HLASITOST = 3;                // 1 = nejtišší, 127 = nejhlasitější

MFRC522 rfid(RFID_SS, RFID_RST);
Servo servo;

const byte CHECK[8] = {0x00, 0x01, 0x02, 0x04, 0x88, 0x50, 0x20, 0x00};
const byte CROSS[8] = {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81};
// vánoční obrázky pro čekání na kartu
const byte TREE[8]    = {0x18, 0x3C, 0x18, 0x3C, 0x7E, 0xFF, 0x18, 0x18};
const byte STAR[8]    = {0x18, 0x18, 0xFF, 0x7E, 0x3C, 0x7E, 0x66, 0x00};
const byte GIFT[8]    = {0x66, 0x18, 0xFF, 0x99, 0xFF, 0x99, 0x99, 0xFF};
const byte SNOWMAN[8] = {0x3C, 0x3C, 0x7E, 0x5A, 0x7E, 0xBD, 0xFF, 0x7E};
const char LETTERS[] = "VESLANOC";
const byte FONT[][7] = {
  {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},
  {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F},
  {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},
  {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
  {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
  {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
  {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},
  {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}};
const char MESSAGE[] = " VESELE VANOCE ";
const byte BALL[8]    = {0x18, 0x3C, 0x7E, 0xDB, 0xA5, 0xFF, 0x7E, 0x3C};
// čekání na kartu bez vánočního tématu: rozbíhající se vlny
const byte WAVE[3][8] = {
  {0x00, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0x3C, 0x24, 0x24, 0x3C, 0x00, 0x00},
  {0x00, 0x7E, 0x42, 0x42, 0x42, 0x42, 0x7E, 0x00}};
const byte PLUS[8]  = {0x18, 0x18, 0x18, 0xFF, 0xFF, 0x18, 0x18, 0x18};
const byte BLANK[8] = {0, 0, 0, 0, 0, 0, 0, 0};
// horních 6 řádků = ikona, spodní řádek = tečky PINu
const byte LOCK[8]     = {0x18, 0x24, 0x24, 0x7E, 0x66, 0x7E, 0x00, 0x00};
const byte KEYICON[8]  = {0x00, 0x60, 0x90, 0x9F, 0x65, 0x00, 0x00, 0x00};
const byte UNLOCKED[8] = {0x0C, 0x12, 0x02, 0x7E, 0x66, 0x66, 0x7E, 0x00};

enum Screen { WAITING, ADDING, PIN_CHECK, PIN_NEW };
Screen screen = WAITING;
byte dots = 0;                           // tečky na displeji
byte keyDots = 0, dialDots = 0;          // zvlášť pro klávesnici a enkodér
bool tampered = false;
const byte ALERT[8] = {0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x18};

void mxSend(byte reg, byte value) {
  digitalWrite(MX_CS, LOW);
  shiftOut(MX_DIN, MX_CLK, MSBFIRST, reg);
  shiftOut(MX_DIN, MX_CLK, MSBFIRST, value);
  digitalWrite(MX_CS, HIGH);
}

void mxShow(const byte img[8]) {
  for (byte row = 0; row < 8; row++) mxSend(row + 1, img[row]);
}

void mxInit() {
  pinMode(MX_DIN, OUTPUT);
  pinMode(MX_CS, OUTPUT);
  pinMode(MX_CLK, OUTPUT);
  mxSend(0x0F, 0);   // test displeje vypnout
  mxSend(0x09, 0);   // bez dekódování číslic
  mxSend(0x0B, 7);   // všech 8 řádků
  mxSend(0x0A, 3);   // jas 0-15
  mxSend(0x0C, 1);   // zapnout
  mxShow(TREE);
}

void servoMove(int angle) {
  servo.attach(SERVO_PIN);
  servo.write(angle);
  delay(600);        // čas na dojetí
  servo.detach();    // ať servo nebzučí a necuká
}

void idle() {
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED, LOW);
}

// číslice 3x5
const byte DIGITS[10][5] = {
  {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1},
  {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 1, 1, 1}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};

void putNumber(byte img[8], byte n) {
  for (byte row = 0; row < 5; row++)
    img[row] = n < 10 ? DIGITS[n][row] << 3
                      : (DIGITS[n / 10][row] << 5) | (DIGITS[n % 10][row] << 1);
}

void drawPin() {
  byte img[8];
  memcpy(img, screen == PIN_NEW ? KEYICON : LOCK, 8);
  if (showNumber) {
    memset(img, 0, 8);
    putNumber(img, encValue);
  }
  img[7] = dots ? (byte)(0xFF << (8 - dots)) : 0;   // tečka za každou klávesu
  mxShow(img);
}

// sloupec x běžícího textu (6 sloupců na znak)
bool textPixel(int x, byte row) {
  int length = strlen(MESSAGE);
  if (x >= length * 6 || x % 6 == 5 || row > 6) return false;
  const char *found = strchr(LETTERS, MESSAGE[x / 6]);
  if (!found) return false;                      // mezera
  return FONT[found - LETTERS][row] & (0x10 >> (x % 6));
}

void drawText(int offset) {
  byte img[8] = {0};
  for (byte row = 0; row < 8; row++)
    for (byte col = 0; col < 8; col++)
      if (textPixel(offset + col, row)) img[row] |= 0x80 >> col;
  mxShow(img);
}

void firework(byte step) {                       // step 0-9
  byte img[8] = {0};
  if (step < 4) {                                // raketa letí nahoru
    img[7 - step] = 0x10;
    if (step) img[8 - step] = 0x10;
  } else {                                       // výbuch se rozlétne
    byte r = (step - 4) / 2 + 1;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) {
        int y = 3 + dy * r, x = 3 + dx * r;
        if ((dx || dy) && y >= 0 && y < 8 && x >= 0 && x < 8) img[y] |= 0x80 >> x;
      }
  }
  mxShow(img);
}

// vánoční program: text, sněžení, stromeček, hvězda, dárek, sněhulák, koule, ohňostroj
void christmas() {
  static byte scene = 0;
  static int frame = 0;
  static byte snow[8];
  byte img[8];
  int length = 20;                               // počet snímků scény (á 150 ms)

  if (scene == 0) {
    length = strlen(MESSAGE) * 6;
    drawText(frame);
  } else if (scene == 1) {
    length = 32;
    for (byte i = 7; i > 0; i--) snow[i] = snow[i - 1];
    snow[0] = (1 << random(8)) | (random(2) ? (1 << random(8)) : 0);
    mxShow(snow);
  } else if (scene == 7) {
    length = 30;
    firework(frame % 10);
  } else {
    const byte *pictures[] = {TREE, STAR, GIFT, SNOWMAN, BALL};
    memcpy(img, pictures[scene - 2], 8);
    bool blink = (frame / 2) % 2;
    if (scene == 2 && blink) { img[3] ^= 0x08; img[4] ^= 0x20; img[5] ^= 0x44; }
    if (scene == 3 && blink) { img[0] |= 0x81; img[7] |= 0x81; }
    if (scene == 4 && blink) { img[0] ^= 0x66; }              // mašle
    if (scene == 6 && blink) { img[3] ^= 0x7E; img[4] ^= 0x7E; }
    // obrázek vyjede zespodu
    for (byte row = 0; row < 8; row++) {
      int from = row - max(0, 8 - frame);
      mxSend(row + 1, from >= 0 ? img[from] : 0);
    }
  }

  if (++frame >= length) {
    frame = 0;
    scene = (scene + 1) % 8;
  }
}

void animate() {     // běží bez delay(), aby šla číst karta i klávesy
  static unsigned long last = 0;
  static unsigned int frame = 0;
  if (millis() - last < 150) return;
  last = millis();
  frame++;
  if (tampered) { mxShow((frame / 2) % 2 ? ALERT : BLANK); return; }
  if (screen == WAITING && showNumber && millis() - lastTurn < 3000) {
    byte img[8] = {0};
    putNumber(img, encValue);
    mxShow(img);
  } else if (screen == WAITING) {
    if (christmasTheme) christmas();
    else mxShow(WAVE[(frame / 2) % 3]);
  }
  else if (screen == ADDING) mxShow((frame / 3) % 2 ? PLUS : BLANK);
}

void wiped() {       // vše smazáno: displej se vymaže po řádcích
  for (byte row = 0; row < 8; row++) mxSend(row + 1, 0xFF);
  beep();
  for (byte row = 0; row < 8; row++) { delay(80); mxSend(row + 1, 0); }
}

void beep() {        // slabé krátké pípnutí
  analogWrite(BUZZER, HLASITOST);
  delay(60);
  digitalWrite(BUZZER, LOW);
}

// číslo klávesy 1-16, nebo 0 když nic není stisknuté
byte scanKeys() {
  byte found = 0;
  for (byte r = 0; r < 4; r++) {
    pinMode(ROWS[r], OUTPUT);
    digitalWrite(ROWS[r], LOW);
    delayMicroseconds(10);
    for (byte c = 0; c < 4; c++)
      if (digitalRead(COLS[c]) == LOW) found = (3 - r) * 4 + c + 1;   // podle zapojení: řádky jsou obráceně
    pinMode(ROWS[r], INPUT);
  }
  return found;
}

void sendKey(byte key) {
  Serial.print("KEY:");
  Serial.println(key);
  if (screen == PIN_CHECK || screen == PIN_NEW) {
    if (keyDots < 8) keyDots++;
    dots = keyDots;
    drawPin();
  }
}

// kvadraturní dekodér: tabulka odfiltruje zákmity
void encoderISR() {
  static const int8_t TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  static byte state = 3;
  state = ((state << 2) | (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT)) & 15;
  encSteps += TABLE[state];
}

void readEncoder() {
  noInterrupts();
  int clicks = encSteps / 4;             // 4 změny = jedno cvaknutí
  encSteps -= clicks * 4;
  interrupts();

  static bool pressed = false;
  static unsigned long changed = 0;
  bool down = digitalRead(ENC_SW) == LOW;
  bool click = false;
  if (down != pressed && millis() - changed > 30) {
    pressed = down;
    changed = millis();
    click = down;
  }
  if (!encoderOn || tampered) return;

  if (clicks) {
    encValue = ((encValue + clicks) % 100 + 100) % 100;
    showNumber = true;
    lastTurn = millis();
    if (screen == PIN_CHECK || screen == PIN_NEW) drawPin();
  }
  if (click) {
    showNumber = true;
    lastTurn = millis();
    Serial.print("DIAL:");
    Serial.println(encValue);
    encValue = 0;                        // další hodnota se točí od nuly
    if (screen == PIN_CHECK || screen == PIN_NEW) {
      if (dialDots < 4) dialDots++;
      dots = dialDots;
      drawPin();
    }
  }
}

void readKeys() {
  static byte last = 0, stable = 0;
  static unsigned long changed = 0;
  byte key = scanKeys();
  if (key != last) { last = key; changed = millis(); }
  if (millis() - changed > 30 && key != stable) {   // odrušení zákmitů
    stable = key;
    if (!key) return;
    showNumber = false;
    sendKey(key);
  }
}

bool loopOk() {
  return digitalRead(TAMPER_PIN) == LOW;
}

bool rfidOk() {
  byte v = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  return v != 0x00 && v != 0xFF;
}

void alarm(const char *reason) {
  if (tampered) return;
  tampered = true;
  EEPROM.update(TAMPER_ADDR, TAMPER_FLAG);
  screen = WAITING;
  digitalWrite(LED_GREEN, LOW);
  digitalWrite(LED_RED, HIGH);
  Serial.print("TAMPER:");
  Serial.println(reason);
  beep();
}

void checkTamper() {
  static unsigned long openSince = 0, lastRfid = 0, lastReport = 0;
  static byte rfidFails = 0;
  unsigned long now = millis();

  if (loopOk()) openSince = 0;
  else if (!openSince) openSince = now;
  else if (now - openSince > 50) alarm("LOOP");

  if (now - lastRfid > 500) {              // 3 chyby po sobě = čtečka odpojená
    lastRfid = now;
    rfidFails = rfidOk() ? 0 : min(rfidFails + 1, 3);
    if (rfidFails == 3) alarm("RFID");
  }

  if (tampered && now - lastReport > 5000) {   // aby se o alarmu dozvěděl i web
    lastReport = now;
    Serial.println("TAMPER:LOCKED");
  }
}

void clearAlarm() {
  rfid.PCD_Init();                         // čtečka mohla být odpojená
  delay(50);
  if (!loopOk() || !rfidOk()) {
    Serial.println(loopOk() ? "TAMPER:RFID" : "TAMPER:LOOP");
    return;
  }
  tampered = false;
  EEPROM.update(TAMPER_ADDR, 0);
  screen = WAITING;
  idle();
  Serial.println("SAFE");
}

void registered() {  // první karta: jen potvrzení, motor stojí
  digitalWrite(LED_GREEN, HIGH);
  mxShow(CHECK);
  beep();
  delay(1500);
  idle();
}

void firework(byte step);

void accessOk() {
  delay(60);
  if (!loopOk() || !rfidOk()) alarm(loopOk() ? "RFID" : "LOOP");
  if (tampered) return;            // po narušení se servo neotevře
  digitalWrite(LED_GREEN, HIGH);
  mxShow(CHECK);
  servoMove(OTEVRENO);
  mxShow(UNLOCKED);
  delay(2000);       // jak dlouho zůstane otevřeno
  if (christmasTheme)
    for (byte i = 0; i < 20; i++) { firework(i % 10); delay(80); }
  servoMove(ZAVRENO);
  idle();
}

void accessDenied() {
  digitalWrite(LED_RED, HIGH);
  mxShow(CROSS);
  beep();
  delay(800);
  idle();
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(100);
  pinMode(TAMPER_PIN, INPUT_PULLUP);
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), encoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_DT), encoderISR, CHANGE);
  for (byte i = 0; i < 4; i++) pinMode(COLS[i], INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  servoMove(ZAVRENO);
  mxInit();
  SPI.begin();
  rfid.PCD_Init();
  delay(50);
  byte v = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  Serial.println((v == 0x00 || v == 0xFF) ? "ERR:RFID" : "READY");
  if (EEPROM.read(TAMPER_ADDR) == TAMPER_FLAG) {
    tampered = true;
    digitalWrite(LED_RED, HIGH);
    Serial.println("TAMPER:LOCKED");
  }
}

void readCommand() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd.startsWith("CFG:") && cmd.length() == 7) {   // klávesnice, enkodér, vánoce
    keypadOn = cmd[4] == '1';
    encoderOn = cmd[5] == '1';
    christmasTheme = cmd[6] == '1';
    return;
  }
  if (cmd == "CLEAR") { clearAlarm(); return; }
  if (tampered) return;            // v alarmu se nic jiného neprovede
  if (cmd == "PIN" || cmd == "NEW") {
    screen = cmd == "PIN" ? PIN_CHECK : PIN_NEW;
    dots = keyDots = dialDots = 0;
    encValue = 0;
    showNumber = false;
    drawPin();
    return;
  }
  if (cmd == "ADD") { screen = ADDING; return; }
  if (cmd == "IDLE") { screen = WAITING; idle(); return; }

  if (screen != ADDING) screen = WAITING;
  if (cmd == "REG") registered();
  else if (cmd == "OK") accessOk();
  else if (cmd == "DENY") accessDenied();
  else if (cmd == "WIPE") wiped();
}

void loop() {
  checkTamper();
  readCommand();    // bez odpovědi webu se nic neotevře
  if (keypadOn) readKeys();
  readEncoder();
  animate();

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return;

  Serial.print("UID:");
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print('0');
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

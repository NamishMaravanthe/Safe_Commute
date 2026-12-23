#include <SPI.h>
#include <MFRC522.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <ESP32Servo.h>
#include <Fonts/FreeSerif18pt7b.h>
#include <Fonts/FreeSerif12pt7b.h>
#include <Fonts/FreeSerif9pt7b.h>
#include <Preferences.h>
Preferences prefs;
// ------------------- RFID Pins -------------------
#define RST_PIN 17
#define SS_PIN 22
MFRC522 mfrc522(SS_PIN, RST_PIN);
// ------------------- TFT Pins --------------------
#define TFT_CS   15
#define TFT_DC    2
#define TFT_RST   4
Adafruit_ILI9341 tft(TFT_CS, TFT_DC, TFT_RST);
// ------------------- Servo Pins -------------------
Servo myservoEntry;
Servo myservoExit;
#define SERVO_ENTRY_PIN 27
#define SERVO_EXIT_PIN  25
// ------------------- Bus Motor + Switch ----------
#define MOTOR_PIN 25
#define SWITCH1_PIN 33
#define SWITCH2_PIN 32
#define BUZZER_PIN 21
// ------------------- Stop Window State ------------
const unsigned long STOP_WINDOW_MS = 6000;
bool stopActive = false;
bool bothGatesOpen = false;
unsigned long stopStartMs = 0;
// ------------------- Seat System -----------------
#define TOTAL_SEATS 12
#define PAIRS (TOTAL_SEATS/2)
enum Category { CAT_FEMALE, CAT_ELDERLY, CAT_DISABLED, CAT_MALE, CAT_NONE };
Category seatPairs[PAIRS][2];

struct Passenger {
  String uid;
  int seatNo;
  Category cat;
  int balance;
  int startStop;
};
Passenger passengers[50];
int passengerCount = 0;

int stopCount = 0;
const int farePerStop = 20;

// ------------------- Switch Debounce -------------
bool lastSwitchState = HIGH;
unsigned long lastSwitchChange = 0;
const unsigned long DEBOUNCE_MS = 50;

// ------------------- Helpers ---------------------
void gateEntryOpen()  { myservoEntry.write(90); }
void gateEntryClose() { myservoEntry.write(0);  }
void gateExitOpen()   { myservoExit.write(90);  }
void gateExitClose()  { myservoExit.write(0);   }

void showLine(const char* a){ tft.println(a); Serial.println(a); }
void showKV(const char* k, int v){ tft.print(k); tft.println(v); Serial.print(k); Serial.println(v); }
void beep(int count) {
  for (int i = 0; i < count; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(70);
    digitalWrite(BUZZER_PIN, LOW);
    delay(70);
  }
}
void saveBalance(String uid, int balance) {
  prefs.begin("busdb", false);      // namespace "busdb", RW
  prefs.putInt(uid.c_str(), balance);
  prefs.end();
}

// Load balance for a UID (default 300 if new)
int loadBalance(String uid) {
  prefs.begin("busdb", true);       // namespace "busdb", read-only
  int balance = prefs.getInt(uid.c_str(), 300);
  prefs.end();
  return balance;
}

// ------------------- UID → Category ---------------
Category getCategoryFromUID(String uid) {
  if (uid=="33 F7 71 33") return CAT_FEMALE;
  if (uid=="93 B0 4C 39") return CAT_MALE;
  if (uid=="A3 60 4C 39") return CAT_ELDERLY;
  if (uid=="33 6E 30 39") return CAT_FEMALE;
  if (uid=="B3 09 73 33") return CAT_MALE;
  if (uid=="93 B0 A9 38") return CAT_FEMALE;
  if (uid=="B3 14 AE 38") return CAT_DISABLED;
  if (uid=="B3 52 87 39") return CAT_MALE;
  if (uid=="A3 81 89 39") return CAT_ELDERLY;
  if (uid=="E3 71 6A 33") return CAT_FEMALE;
  if (uid=="23 2E 81 0C") return CAT_DISABLED;
  if (uid=="0A A9 AA 82") return CAT_MALE;
  if (uid=="9A 06 BC 81") return CAT_ELDERLY;
  if (uid=="9C 0B 9B 22") return CAT_MALE;
  return CAT_MALE;
}


// ------------------- Setup -------------------------
void setup() {
  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();
    gateEntryOpen();
    delay(1000);
    gateEntryClose();
  // TFT init
  tft.begin();
  tft.setRotation(4);
  tft.fillScreen(ILI9341_BLACK);
  tft.setFont(&FreeSerif18pt7b); 
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(15, 50);
  showLine("SafeCommute Ready");
  tft.setTextColor(ILI9341_MAGENTA);
  tft.setCursor(65,100);
  tft.print("!WELCOME!");
  tft.setCursor(20,160);
  tft.setFont(&FreeSerif12pt7b);
  tft.setTextColor(ILI9341_GREEN);
  tft.print("Please Tap Your Card/Tag on"); 
  tft.setCursor(100,185);           
  tft.print("the Scanner");
  tft.setFont(&FreeSerif18pt7b); 
    {
  delay(2500);
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextColor(ILI9341_RED);
  tft.setFont(&FreeSerif12pt7b);
  tft.setCursor(30,50);
  tft.print("AVAILABLE SEATS: "); tft.print(TOTAL_SEATS-passengerCount);
  tft.setCursor(20,160);
  tft.setTextColor(ILI9341_GREEN);
  tft.print("Please Tap Your Card/Tag on"); 
  tft.setCursor(100,185);           
  tft.print("the Scanner");
  }
  // Servos
  myservoEntry.setPeriodHertz(50);
  myservoExit.setPeriodHertz(50);
  myservoEntry.attach(SERVO_ENTRY_PIN, 500, 2400);
  myservoExit.attach(SERVO_EXIT_PIN, 500, 2400);
  gateEntryClose();
  gateExitClose();

  // Motor + switch
  pinMode(MOTOR_PIN, OUTPUT);
  digitalWrite(MOTOR_PIN, LOW);
  pinMode(SWITCH1_PIN, INPUT_PULLUP);
  pinMode(SWITCH2_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
      gateEntryOpen();
      delay(1000);
      gateEntryClose();

  // Init seats
  for (int i=0;i<PAIRS;i++) {
    seatPairs[i][0]=CAT_NONE;
    seatPairs[i][1]=CAT_NONE;
  }


}

// ------------------- Seat Assignment -----------------
int assignSeat(Category c, String uid) {
  for (int i=0; i<passengerCount; i++) {
    if (passengers[i].uid == uid) return passengers[i].seatNo;
  }

  int balance = loadBalance(uid); 
  passengers[passengerCount].balance = balance; 
  saveBalance(uid, balance); // ensure saved return seatNo;

  if (c==CAT_FEMALE || c==CAT_ELDERLY || c==CAT_DISABLED) {
    for (int i=0;i<PAIRS;i++) {
      for (int j=0;j<2;j++) {
        if (seatPairs[i][j]==CAT_NONE) {
          int other=(j==0)?1:0;
          if (seatPairs[i][other]==CAT_NONE || seatPairs[i][other]==CAT_FEMALE ||
              seatPairs[i][other]==CAT_ELDERLY || seatPairs[i][other]==CAT_DISABLED) {

            seatPairs[i][j]=c;
            int seatNo=(i*2+j+1);
            // Arduino-safe struct assignment
            passengers[passengerCount].uid = uid;
            passengers[passengerCount].seatNo = seatNo;
            passengers[passengerCount].cat = c;
            passengers[passengerCount].balance = balance;
            passengers[passengerCount].startStop = stopCount;
            passengerCount++;
            return seatNo;
          }
        }
      }
    }
  }

  if (c==CAT_MALE) {
    for (int i=0;i<PAIRS;i++) {
      for (int j=0;j<2;j++) {
        if (seatPairs[i][j]==CAT_NONE) {
          int other=(j==0)?1:0;
          if (seatPairs[i][other]==CAT_NONE || seatPairs[i][other]==CAT_MALE) {
            seatPairs[i][j]=c;
            int seatNo=(i*2+j+1);
            passengers[passengerCount].uid = uid;
            passengers[passengerCount].seatNo = seatNo;
            passengers[passengerCount].cat = c;
            passengers[passengerCount].balance = balance;
            passengers[passengerCount].startStop = stopCount;
            passengerCount++;
            return seatNo;
          }
        }
      }
    }
  }
  return -1;
}

// ------------------- Seat Release -------------------
int releaseSeat(String uid, int &farePaid, int &balLeft) {
  for (int i=0;i<passengerCount;i++) {
    if (passengers[i].uid==uid) {
      int seatNo=passengers[i].seatNo;
      int pair=(seatNo-1)/2;
      int idx=(seatNo-1)%2;
      seatPairs[pair][idx]=CAT_NONE;

      int stopsTravelled = stopCount - passengers[i].startStop;
      farePaid = stopsTravelled * farePerStop;
      balLeft = passengers[i].balance;
      saveBalance(uid, balLeft);

      for (int j=i;j<passengerCount-1;j++) passengers[j]=passengers[j+1];
      passengerCount--;
      return seatNo;
    }
  }
  return -1;
}

// ------------------- Displays -----------------------
void showEntry(Category c, int seatNo, int balance) {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextColor(ILI9341_BLUE);
  tft.setFont(&FreeSerif18pt7b);
  tft.setCursor(30,50);
  if (seatNo==-1) {
    showLine("No Seat Available");
    {beep(3);}
  } else {
    tft.print("Seat Assigned: "); tft.println(seatNo);
    Serial.print("Seat Assigned: "); Serial.println(seatNo);

    tft.setCursor(30,100);
    tft.print("Category: "); Serial.print("Category: ");
    if (c==CAT_FEMALE) { tft.println("Female"); Serial.println("Female"); }
    else if (c==CAT_ELDERLY) { tft.println("Elderly"); Serial.println("Elderly"); }
    else if (c==CAT_DISABLED) { tft.println("Disabled"); Serial.println("Disabled"); }
    else { tft.println("Male"); Serial.println("Male"); }
    tft.setTextColor(ILI9341_GREEN);
  }
  {
  tft.setCursor(30,150);
  showKV("Seats Left: ", TOTAL_SEATS-passengerCount);
  tft.setCursor(30,200);
  tft.print("Balance: "); tft.print(balance);
  }
  {
  delay(1500);
  tft.fillScreen(ILI9341_BLACK);
  tft.setFont(&FreeSerif12pt7b);
  tft.setTextColor(ILI9341_RED);
  tft.setCursor(30,50);
  tft.print("AVAILABLE SEATS: "); tft.print(TOTAL_SEATS-passengerCount);
  tft.setCursor(20,160);
  tft.setTextColor(ILI9341_GREEN);
  tft.print("Please Tap Your Card/Tag on"); 
  tft.setCursor(100,185);           
  tft.print("the Scanner");
  }
}

void showExit(int seatNo, int farePaid, int balLeft) {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextColor(ILI9341_GREEN);
  tft.setFont(&FreeSerif18pt7b);
  tft.setCursor(20,70);
  if (seatNo==-1) {
    showLine("Card Not Found (Exit)");
  } else {
    tft.print("Seat Released: "); tft.println(seatNo);
    Serial.print("Seat Released: "); Serial.println(seatNo);
    tft.setCursor(20,120);
    showKV("Fare Paid: Rs ", farePaid);
    tft.setCursor(20,170);
    showKV("Balance Left: Rs ", balLeft);
  }
  {
  delay(1500);
  tft.fillScreen(ILI9341_BLACK);
  tft.setFont(&FreeSerif12pt7b);
  tft.setCursor(30,50);
  tft.setTextColor(ILI9341_RED);
  tft.print("AVAILABLE SEATS: "); tft.print(TOTAL_SEATS-passengerCount);
  tft.setCursor(20,160);
  tft.setTextColor(ILI9341_GREEN);
  tft.print("Please Tap Your Card/Tag on"); 
  tft.setCursor(100,185);           
  tft.print("the Scanner");
  }
}

// ------------------- Stop Handling -------------------
void startStopWindow() {
  stopActive = true;
  bothGatesOpen = false;
  stopStartMs = millis();
  digitalWrite(MOTOR_PIN, LOW);

  stopCount++;
  Serial.print("Stop Reached: "); Serial.println(stopCount);

for (int i=0; i<passengerCount; i++) {
  passengers[i].balance -= farePerStop;
  if (passengers[i].balance < 0) passengers[i].balance = 0;

  saveBalance(passengers[i].uid, passengers[i].balance);  // ✅ update DB
}

 {
  tft.fillScreen(ILI9341_BLACK);
  tft.setCursor(25,50);
  tft.setFont(&FreeSerif18pt7b);
  if (passengerCount >= TOTAL_SEATS) {
    showLine("Bus Full! Exit Only");
    gateExitOpen();
    gateEntryClose();
  } 
  else {
    tft.setCursor(35,120);
    tft.print("Entry + Exit Open");
    gateExitOpen();
    gateEntryOpen();
    bothGatesOpen = true;
  }
}

  digitalWrite(MOTOR_PIN, LOW);
}

//void maybeCloseStopWindow() {
//  if (stopActive && (millis() - stopStartMs >= STOP_WINDOW_MS)) {
//    gateEntryClose();
//    gateExitClose();
//    stopActive = false;
//    Serial.println("Stop window closed.");
//  }
//}

void maybeOpenEntryAfterExit() {
  if (stopActive && passengerCount == (TOTAL_SEATS-1)) { // only open if seats available
    Serial.println("Seat freed during stop → Opening entry.");
    gateEntryOpen();

    tft.fillScreen(ILI9341_BLACK);
    tft.setFont(&FreeSerif18pt7b);
    tft.setCursor(75,50);
    showLine("Space Freed");
    tft.setCursor(75,120);
    showLine("Entry Open");
    delay(3000);

    // Restore main screen
    tft.fillScreen(ILI9341_BLACK);
    tft.setFont(&FreeSerif12pt7b);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(30, 50);
    tft.print("AVAILABLE SEATS: "); tft.print(TOTAL_SEATS-passengerCount);
    tft.setTextColor(ILI9341_GREEN);
    tft.setCursor(20, 160);
    tft.print("Please Tap Your Card/Tag on"); 
    tft.setCursor(100, 185);           
    tft.print("the Scanner");
    digitalWrite(MOTOR_PIN, LOW);
  } else {
    gateEntryClose(); // bus full → keep entry closed
    Serial.println("Entry remains closed: Bus full.");
    digitalWrite(MOTOR_PIN, LOW);
  }
}


 
 void loop() {
  // --- Switch 1 = STOP BUS ---
  {
    bool sw1 = digitalRead(SWITCH1_PIN);
    static bool lastSw1 = HIGH;
    static unsigned long lastSw1Change = 0;
    static bool handled1 = false;

    if (sw1 != lastSw1) {
      lastSw1Change = millis();
      lastSw1 = sw1;
    }
    if ((millis() - lastSw1Change) > DEBOUNCE_MS) {
      if (sw1 == LOW && !handled1) {
        Serial.println("Switch 1 PRESSED → STOP bus");
        digitalWrite(MOTOR_PIN, LOW);      // stop motor
        startStopWindow();   
        digitalWrite(MOTOR_PIN, LOW);              // open gates, update stop
        {digitalWrite(BUZZER_PIN, HIGH);    // short beep
        delay(100);
        digitalWrite(BUZZER_PIN, LOW);}
        {        delay(1500);
          // --- Restore main screen ---
         tft.fillScreen(ILI9341_BLACK);
         tft.setFont(&FreeSerif12pt7b);
         tft.setTextColor(ILI9341_RED);
         tft.setCursor(30, 50);
         tft.print("AVAILABLE SEATS: ");
         tft.print(TOTAL_SEATS-passengerCount);
         tft.setTextColor(ILI9341_GREEN);
         tft.setCursor(20, 160);
         tft.print("Please Tap Your Card/Tag on"); 
         tft.setCursor(100,185);           
         tft.print("the Scanner"); }
         digitalWrite(MOTOR_PIN, LOW);
        handled1 = true;
      } else if (sw1 == HIGH) {
        handled1 = false; 
        digitalWrite(MOTOR_PIN, LOW);                 // reset
      }
      digitalWrite(MOTOR_PIN, LOW);
    }
    digitalWrite(MOTOR_PIN, LOW);
  }

  // --- Switch 2 = START BUS ---
  {
    bool sw2 = digitalRead(SWITCH2_PIN);
    static bool lastSw2 = HIGH;
    static unsigned long lastSw2Change = 0;
    static bool handled2 = false;

    if (sw2 != lastSw2) {
      lastSw2Change = millis();
      lastSw2 = sw2;
    }
    if ((millis() - lastSw2Change) > DEBOUNCE_MS) {
      if (sw2 == LOW && !handled2) {
        Serial.println("Switch 2 PRESSED → START bus");
        digitalWrite(MOTOR_PIN, HIGH);     // start motor
        gateEntryClose();                  // close gates
        gateExitClose();
        digitalWrite(MOTOR_PIN, HIGH);
        digitalWrite(BUZZER_PIN, HIGH);    // short beep
        delay(100);
        digitalWrite(BUZZER_PIN, LOW);
        // --- TFT output for START ---
        tft.fillScreen(ILI9341_BLACK);
        tft.setFont(&FreeSerif18pt7b);
        tft.setTextColor(ILI9341_GREEN);
        tft.setCursor(35, 120);
        tft.println("BUS STARTED");
        Serial.println("BUS STARTED");
        delay(1500);
          // --- Restore main screen ---
    tft.fillScreen(ILI9341_BLACK);
    tft.setFont(&FreeSerif12pt7b);
    tft.setTextColor(ILI9341_RED);
    tft.setCursor(30, 50);
    tft.print("AVAILABLE SEATS: ");
    tft.print(TOTAL_SEATS-passengerCount);
    tft.setTextColor(ILI9341_GREEN);
    tft.setCursor(20, 160);
    tft.print("Please Tap Your Card/Tag on"); 
    tft.setCursor(100,185);           
    tft.print("the Scanner");  
    digitalWrite(MOTOR_PIN, HIGH);                     // show for 1.5 sec


        handled2 = true;
      } else if (sw2 == HIGH) {
        handled2 = false;                  // reset
      }
      digitalWrite(MOTOR_PIN, HIGH);
    }
    digitalWrite(MOTOR_PIN, HIGH);
  }
  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    String content="";
    for (byte i=0;i<mfrc522.uid.size;i++) {
      if (mfrc522.uid.uidByte[i]<0x10) content+=" 0"; else content+=" ";
      content+=String(mfrc522.uid.uidByte[i],HEX);
    }
    content.toUpperCase();  // ✅ just call, do not assign
    content=content.substring(1);
    Serial.println("UID: "+content);

    digitalWrite(BUZZER_PIN, HIGH);
    delay(70);
    digitalWrite(BUZZER_PIN, LOW);

    int farePaid=0, balLeft=0;
    int released = releaseSeat(content, farePaid, balLeft);
    if (released != -1) {
      showExit(released, farePaid, balLeft);
      maybeOpenEntryAfterExit();
    } else if (passengerCount < TOTAL_SEATS) {
      Category cat = getCategoryFromUID(content);
      int seatNo = assignSeat(cat, content);
      int balance = passengers[passengerCount-1].balance;
      showEntry(cat, seatNo, balance);
    } else {
      tft.fillScreen(ILI9341_BLACK);
      tft.setFont(&FreeSerif18pt7b);
      tft.setTextColor(ILI9341_BLUE);
      tft.setCursor(30,130);
      showLine("Full: Entry Denied");
      digitalWrite(BUZZER_PIN, HIGH);
      delay(1000);
      digitalWrite(BUZZER_PIN, LOW);
        {
       delay(1500);
       tft.fillScreen(ILI9341_BLACK);      
       tft.setTextColor(ILI9341_RED);
       tft.setFont(&FreeSerif12pt7b);
       tft.setCursor(30,50);
       tft.print("AVAILABLE SEATS: "); tft.print(TOTAL_SEATS-passengerCount);
       tft.setTextColor(ILI9341_GREEN);
       tft.setCursor(20,160);
       tft.print("Please Tap Your Card/Tag on"); 
       tft.setCursor(100,185);           
       tft.print("the Scanner");
  }
    }

    mfrc522.PICC_HaltA();
  }

  //maybeCloseStopWindow();
}

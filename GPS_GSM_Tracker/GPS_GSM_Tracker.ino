/*
 * Portable GPS/GSM Asset & Person Tracking Device
 * MCU: ATmega328P
 *
 * Pin assumptions (from schematic):
 *   - J1 (6-pin, 100mil) is an FTDI-style programming/debug header,
 *     so it uses the hardware UART (D0/D1). That means GPS and the
 *     GSM module (labeled "TT") each need a SoftwareSerial port.
 *   - Buzzer signal -> D13 / PB5 (matches the "13" label in the schematic).
 *   - If your actual wiring differs, only the #defines below need to change.
 *
 * Required libraries (Arduino IDE > Library Manager):
 *   - TinyGPSPlus (by Mikal Hart)
 *   - SoftwareSerial (bundled with Arduino IDE)
 */

#include <SoftwareSerial.h>
#include <TinyGPSPlus.h>

// ---------------- User configuration ----------------
#define USER_PHONE_NUMBER   "+10000000000"   // <-- set the number that should receive alerts

#define GPS_RX_PIN   2   // Arduino RX <- GPS TX
#define GPS_TX_PIN   3   // Arduino TX -> GPS RX
#define GSM_RX_PIN   4   // Arduino RX <- GSM module TX
#define GSM_TX_PIN   5   // Arduino TX -> GSM module RX
#define BUZZER_PIN   13

#define GPS_BAUD     9600
#define GSM_BAUD     9600

#define GPS_TIMEOUT_MS        60000UL   // 60s: no fix -> send error SMS
#define MOVEMENT_THRESHOLD_M  20.0      // min movement (meters) before sending an update
#define BUZZER_BEEP_MS        300
// ------------------------------------------------------

SoftwareSerial gpsSerial(GPS_RX_PIN, GPS_TX_PIN);
SoftwareSerial gsmSerial(GSM_RX_PIN, GSM_TX_PIN);
TinyGPSPlus gps;

unsigned long lastFixTime = 0;
bool gpsErrorSent = false;
bool hasFix = false;
double lastSentLat = 0.0;
double lastSentLng = 0.0;

void setup() {
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  gpsSerial.begin(GPS_BAUD);
  gsmSerial.begin(GSM_BAUD);

  initGSM();
  lastFixTime = millis();
}

void loop() {
  while (gpsSerial.available()) {
    gps.encode(gpsSerial.read());
  }

  if (gps.location.isValid() && gps.location.isUpdated()) {
    lastFixTime = millis();
    gpsErrorSent = false;
    onLocationFix(gps.location.lat(), gps.location.lng());
  }

  if (!gpsErrorSent && (millis() - lastFixTime > GPS_TIMEOUT_MS)) {
    sendSMS("ALERT: GPS problem - unable to get a location fix.");
    gpsErrorSent = true;
  }
}

void onLocationFix(double lat, double lng) {
  if (!hasFix) {
    hasFix = true;
    lastSentLat = lat;
    lastSentLng = lng;
    beep();
    sendSMS(buildLocationMessage(lat, lng));
    return;
  }

  double movedMeters = TinyGPSPlus::distanceBetween(lastSentLat, lastSentLng, lat, lng);
  if (movedMeters >= MOVEMENT_THRESHOLD_M) {
    lastSentLat = lat;
    lastSentLng = lng;
    beep();
    sendSMS(buildLocationMessage(lat, lng));
  }
}

String buildLocationMessage(double lat, double lng) {
  String msg = "Location update:\nhttps://maps.google.com/?q=";
  msg += String(lat, 6);
  msg += ",";
  msg += String(lng, 6);
  return msg;
}

void beep() {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(BUZZER_BEEP_MS);
  digitalWrite(BUZZER_PIN, LOW);
}

void initGSM() {
  delay(3000);              // let the GSM module finish booting
  gsmSerial.println("AT");
  delay(500);
  gsmSerial.println("AT+CMGF=1");  // text mode SMS
  delay(500);
}

void sendSMS(const String &message) {
  gsmSerial.print("AT+CMGS=\"");
  gsmSerial.print(USER_PHONE_NUMBER);
  gsmSerial.println("\"");
  delay(500);
  gsmSerial.print(message);
  delay(200);
  gsmSerial.write(26);   // Ctrl+Z sends the SMS
  delay(3000);
}

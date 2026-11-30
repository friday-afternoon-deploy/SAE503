/*
  SAE 503 - Mission 2 : ESP8266 = prise connectée simulée, en MQTTS (TLS, port 8883)

  Topics (contrat du groupe), avec MAISON="maison1" et OBJET="esp1" :
    maison1/esp1/set    <- ON / OFF          (reçu, QoS 1)
    maison1/esp1/etat   -> ON / OFF          (publié, retenu)
    maison1/esp1/conso  -> puissance en W    (publié, retenu, toutes les 30 s et à chaque changement)
    maison1/esp1/dispo  -> online / offline  (retenu ; "offline" = dernière volonté du broker)

  Sécurité : le broker est authentifié par le certificat de l'autorité SAE503-CA (CA_CERT ci-dessous).
  Le broker est contacté par son adresse IP : la chaîne de certification est vérifiée, mais pas le nom
  (le certificat contient l'IP en SAN, que BearSSL ne compare pas). À justifier à l'oral.
  La validité du certificat dépend de l'heure : NTP, avec une heure de secours si Internet est coupé.

  Bibliothèque : PubSubClient (Nick O'Leary). Carte : ESP8266 (core 3.x).
*/
#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <time.h>

// ---------------------------------------------------------------- à adapter
const char* WIFI_SSID = "SAE-GR3IOM";
const char* WIFI_PASS = "A_REMPLACER";      // NE JAMAIS envoyer le vrai mot de passe sur GitHub
IPAddress MQTT_HOST(192, 168, 50, 136);     // Raspberry Pi (adresse fixe)
const uint16_t MQTT_PORT = 8883;            // MQTT en TLS
const char* MQTT_USER = "esp1";
const char* MQTT_PASS = "A_REMPLACER";      // NE JAMAIS envoyer le vrai mot de passe sur GitHub

const char* MAISON = "maison1";
const char* OBJET  = "esp1";
const int PUISSANCE_W = 1700;               // puissance de l'appareil simulé (chauffe-eau) quand la prise est ON
const unsigned long PERIODE_CONSO_MS = 30000;
const time_t HEURE_SECOURS = 1796040000;    // 30/11/2026 12:00 UTC, utilisée seulement si NTP échoue (certificat valide du 27/11/2026 au 27/11/2027)
// ----------------------------------------------------------------

// Certificat de l'autorité (public) : infra/mosquitto/certs/ca.crt
static const char CA_CERT[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIDCTCCAfGgAwIBAgIULDf7Ey+E082jjjy7WBgkGKklitMwDQYJKoZIhvcNAQEL
BQAwFDESMBAGA1UEAwwJU0FFNTAzLUNBMB4XDTI2MTEyNzEyMDY1OFoXDTI3MTEy
NzEyMDY1OFowFDESMBAGA1UEAwwJU0FFNTAzLUNBMIIBIjANBgkqhkiG9w0BAQEF
AAOCAQ8AMIIBCgKCAQEAqrgiZMYmwY3Vb6BY5+nFAtIu94X83I9EZbd/L3TrX+da
DxdVcmSxz16yrJR8GDUVjxtrzZ2pKwGbq5psIdPNBu5cX/hMJXYp4O4VXTeNXgRy
VMM1USqIzftsst+20O+l88dTYReoyaOZczs3VnkbdAOC1DOeDSmJFyhW15a984wU
qMWcnprxm6CrHObJz8mO1/zMfNhLQAC6vMLDgDsi1ETC8OfUZHrBUYZVKr1fCwPW
VOjDmme26fR2OZL9AyUwnAYPwec4/7IyL/6H9xvC340g2ZJWGO1tqrePMiHaOQqt
8w0tRKU/dIMszDpA65wG0JfTMuUnclKGuvO2VbhvjQIDAQABo1MwUTAdBgNVHQ4E
FgQU7YPCRNz8PsZzblqVteEDnqMQ49cwHwYDVR0jBBgwFoAU7YPCRNz8PsZzblqV
teEDnqMQ49cwDwYDVR0TAQH/BAUwAwEB/zANBgkqhkiG9w0BAQsFAAOCAQEAYSKU
gE4mQ+hyIwA6ynDPI/fUvCIRt8nKC8u96whPe5ZsBNBN7upTUE+zBpKiySRgJ1JF
gyJBKFI167p7pC0VlFBSXDd8ypesJosgFPUAXCRReRKl3eGrmANoW7D9xZNRrWUX
hxkg/7N2HehNJjkPltBEsSyI7yDoOI9za2y2RCjZO67nc1aYwRP1LU3dz2dfHfbZ
krtOaLuUM9qdR75+Rixy6wMBiK3RRYWOc8OEsuEWLGyjpqmCZyUXG0333/xplDO8
RxM593q1eBMl5sJSjit/JVWTbmrO4LhRY7XrGCqeLSIOONoPxHAcXn4/MFNn4Of+
B7SZvO/PDlPRtGtVzQ==
-----END CERTIFICATE-----
)EOF";

char tSet[48], tEtat[48], tConso[48], tDispo[48];
BearSSL::WiFiClientSecure espClient;
BearSSL::X509List caCert(CA_CERT);
PubSubClient mqtt(espClient);
bool allume = false;
unsigned long dernierConso = 0;

void appliquer(bool on) {
  allume = on;
  digitalWrite(LED_BUILTIN, on ? LOW : HIGH);   // LED allumée = prise ON
}

void publierEtat() {
  mqtt.publish(tEtat, allume ? "ON" : "OFF", true);   // true = message retenu
}

void publierConso() {
  char buf[12];
  snprintf(buf, sizeof(buf), "%d", allume ? PUISSANCE_W : 0);
  mqtt.publish(tConso, buf, true);                    // retenu : lire_conso() répond tout de suite
  dernierConso = millis();
}

void onMessage(char* topic, byte* payload, unsigned int len) {
  String msg;
  for (unsigned int i = 0; i < len; i++) msg += (char)payload[i];
  msg.trim();
  msg.toUpperCase();
  Serial.printf("Message reçu sur %s : %s\n", topic, msg.c_str());
  if (msg == "ON") appliquer(true);
  else if (msg == "OFF") appliquer(false);
  else return;                                  // message inconnu : on ignore
  publierEtat();
  publierConso();
}

void connecterWifi() {
  Serial.printf("Connexion au Wi-Fi %s ", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.printf("\nWi-Fi OK, IP = %s\n", WiFi.localIP().toString().c_str());
}

// Le certificat n'est valide que dans un intervalle de dates : l'ESP doit connaître l'heure.
void synchroniserHeure() {
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  Serial.print("Synchronisation de l'heure ");
  time_t maintenant = time(nullptr);
  unsigned long t0 = millis();
  while (maintenant < 1700000000 && millis() - t0 < 10000) {
    delay(500);
    Serial.print(".");
    maintenant = time(nullptr);
  }
  if (maintenant < 1700000000) {
    Serial.println("\nNTP indisponible : heure de secours utilisée");
    espClient.setX509Time(HEURE_SECOURS);
  } else {
    Serial.printf("\nHeure OK (%ld)\n", (long)maintenant);
  }
}

void connecterMqtt() {
  while (!mqtt.connected()) {
    String id = String("esp-") + OBJET + "-" + String(ESP.getChipId(), HEX);
    Serial.printf("Connexion MQTTS à %s:%u ... ", MQTT_HOST.toString().c_str(), MQTT_PORT);
    if (mqtt.connect(id.c_str(), MQTT_USER, MQTT_PASS, tDispo, 1, true, "offline")) {   // dernière volonté
      Serial.println("OK");
      mqtt.subscribe(tSet, 1);                  // QoS 1 pour les ordres
      mqtt.publish(tDispo, "online", true);
      publierEtat();
      publierConso();
    } else {
      char erreurTls[120];
      espClient.getLastSSLError(erreurTls, sizeof(erreurTls));
      Serial.printf("échec (code MQTT %d, TLS : %s), nouvel essai dans 5 s\n", mqtt.state(), erreurTls);
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  appliquer(false);                             // au démarrage : prise éteinte

  snprintf(tSet,   sizeof(tSet),   "%s/%s/set",   MAISON, OBJET);
  snprintf(tEtat,  sizeof(tEtat),  "%s/%s/etat",  MAISON, OBJET);
  snprintf(tConso, sizeof(tConso), "%s/%s/conso", MAISON, OBJET);
  snprintf(tDispo, sizeof(tDispo), "%s/%s/dispo", MAISON, OBJET);

  connecterWifi();
  espClient.setTrustAnchors(&caCert);           // seule l'autorité SAE503-CA est de confiance
  espClient.setBufferSizes(512, 512);           // économise la mémoire de l'ESP8266
  synchroniserHeure();
  mqtt.setServer(MQTT_HOST, MQTT_PORT);         // adresse IP : pas de vérification du nom
  mqtt.setCallback(onMessage);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connecterWifi();
  if (!mqtt.connected()) connecterMqtt();
  mqtt.loop();
  if (millis() - dernierConso >= PERIODE_CONSO_MS) publierConso();
}

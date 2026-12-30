/*
 * Video YouTube (Short): https://youtube.com/shorts/GVqS-ihHuK8
 * Video tutorial lengkap: https://www.youtube.com/watch?v=Bwxc54-v-nE
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */
/*
 * Router Restart Sendiri Saat Hang — ESP32 + relay 1 channel
 * + buzzer + OLED.
 *
 * Masalah: router WiFi rumah hang — WiFi tersambung tapi
 * tidak ada internet, atau nama WiFi hilang — dan cara
 * sembuhnya selama ini cabut-colok adaptor router manual.
 * Paling menyebalkan kalau hang tengah malam atau saat
 * rumah kosong.
 *
 * Alat ini: ESP32 dengan daya adaptor 5V TERPISAH ikut
 * bergabung ke WiFi router yang diawasi. Tiap 30 detik
 * ESP32 mengecek sambungan WiFi + koneksi internet. Gagal
 * 3 kali beruntun = router dianggap hang, relay memutus
 * kabel positif adaptor DC router selama 10 detik, lalu
 * menyambung lagi. Router boot ulang sendiri, WiFi
 * kembali tanpa ada orang di rumah.
 *
 * Kontak relay yang dipakai COM-NC (normally closed):
 * saat ESP32 mati atau relay tidak aktif, adaptor tetap
 * tersambung ke router seperti tanpa alat. Kegagalan alat
 * tidak mematikan router.
 *
 * Jujur: alat ini restart router yang hang, BUKAN
 * memperbaiki gangguan internet dari provider. Karena itu
 * maksimal 3 restart per jam; sesudah itu alat berhenti
 * dan buzzer berbunyi. Cek tegangan + polaritas adaptor
 * router sebelum memotong kabel DC-nya. JANGAN potong
 * kabel PLN 220V — relay hanya di kabel DC tegangan rendah.
 *
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 */

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ===================== KONFIGURASI =====================
// WiFi router yang diawasi (isi sesuai router Anda)
const char *WIFI_SSID     = "NAMA_WIFI_ROUTER_ANDA";
const char *WIFI_PASSWORD = "PASSWORD_WIFI_ANDA";

// Pin (harus sama persis dengan skema)
const uint8_t PIN_RELAY       = 12;  // modul relay 1 channel, aktif LOW
const uint8_t PIN_BUZZER      = 13;  // buzzer aktif 5V lewat NPN 2N2222
const uint8_t PIN_LED_MERAH   = 25;  // hang / jatah restart habis
const uint8_t PIN_LED_HIJAU   = 26;  // WiFi normal
const uint8_t PIN_TOMBOL      = 32;  // reset jatah restart, ke GND
const uint8_t PIN_OLED_SDA    = 21;
const uint8_t PIN_OLED_SCL    = 22;

// Modul relay 1 channel umumnya aktif LOW
const uint8_t RELAY_AKTIF = LOW;

// Ambang keputusan (sesuaikan dengan router Anda)
const uint32_t INTERVAL_CEK_MS   = 30UL * 1000UL;       // cek tiap 30 detik
const uint8_t  GAGAL_BERUNTUN    = 3;                   // gagal 3x beruntun = hang
const uint32_t PUTUS_DAYA_MS     = 10UL * 1000UL;       // daya router diputus 10 detik
const uint32_t TUNGGU_BOOT_MS    = 2UL * 60UL * 1000UL; // tunggu router boot 2 menit
const uint8_t  MAKS_RESTART_JAM  = 3;                   // maks 3 restart per jam
const uint32_t JENDELA_JAM_MS    = 60UL * 60UL * 1000UL;
const uint32_t TIMEOUT_CEK_MS    = 3000;                // timeout koneksi internet

// Server cek internet: DNS publik 1.1.1.1 port 53 (TCP)
const char *SERVER_CEK = "1.1.1.1";
const uint16_t PORT_CEK = 53;

// ===================== KEADAAN =====================
enum Keadaan { NORMAL, PUTUS_DAYA, TUNGGU_BOOT, JATAH_HABIS };
Keadaan keadaan = NORMAL;

uint8_t gagalBeruntun = 0;
uint8_t jumlahRestart = 0;          // total sejak alat menyala
uint8_t restartJamIni = 0;          // restart dalam jendela 1 jam
uint32_t jendelaMulaiMs = 0;
uint32_t cekTerakhirMs = 0;
uint32_t keadaanMulaiMs = 0;
bool wifiNormal = false;

Adafruit_SSD1306 oled(128, 64, &Wire, -1);

// ===================== RELAY =====================
// Relay energize = kontak COM-NC membuka = daya router
// putus. Relay lepas = kontak NC menyambung = router
// menyala. Keadaan aman (alat mati) adalah router menyala.
void putusDayaRouter(bool putus) {
  digitalWrite(PIN_RELAY, putus ? RELAY_AKTIF : !RELAY_AKTIF);
}

// ===================== CEK JARINGAN =====================
// Sehat = tersambung ke WiFi router DAN bisa koneksi TCP
// ke server internet. Router hang biasanya gagal salah
// satunya: SSID hilang, atau tersambung tapi tidak ada
// lalu lintas internet.
bool jaringanSehat() {
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }
  WiFiClient klien;
  klien.setTimeout(TIMEOUT_CEK_MS / 1000);
  bool tersambung = klien.connect(SERVER_CEK, PORT_CEK);
  if (tersambung) {
    klien.stop();
  }
  return tersambung;
}

void sambungWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// ===================== TAMPILAN =====================
void tampilkan(const char *barisStatus) {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("ROUTER PENGAWAS");
  oled.setTextSize(2);
  oled.setCursor(0, 16);
  oled.println(barisStatus);
  oled.setTextSize(1);
  oled.setCursor(0, 40);
  oled.print("Restart total: ");
  oled.println(jumlahRestart);
  oled.setCursor(0, 52);
  oled.print("Sisa jatah jam ini: ");
  oled.println(MAKS_RESTART_JAM - restartJamIni);
  oled.display();
}

void bunyiBuzzer(uint8_t kali, uint16_t lamaMs) {
  for (uint8_t i = 0; i < kali; i++) {
    digitalWrite(PIN_BUZZER, HIGH);
    delay(lamaMs);
    digitalWrite(PIN_BUZZER, LOW);
    delay(150);
  }
}

// ===================== SETUP & LOOP =====================
void setup() {
  pinMode(PIN_RELAY, OUTPUT);
  putusDayaRouter(false);  // router menyala sejak awal
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_LED_MERAH, OUTPUT);
  pinMode(PIN_LED_HIJAU, OUTPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  tampilkan("MULAI");

  sambungWifi();
  jendelaMulaiMs = millis();
  // Beri router kesempatan: cek pertama sesudah 1 interval
  cekTerakhirMs = millis();
}

void loop() {
  uint32_t sekarang = millis();

  // Tombol: reset jatah restart jam ini secara manual
  if (digitalRead(PIN_TOMBOL) == LOW) {
    restartJamIni = 0;
    jendelaMulaiMs = sekarang;
    gagalBeruntun = 0;
    if (keadaan == JATAH_HABIS) {
      keadaan = NORMAL;
    }
    bunyiBuzzer(1, 120);
    delay(300);  // anti-bouncing sederhana
  }

  // Jendela 1 jam bergeser: jatah restart pulih
  if (sekarang - jendelaMulaiMs >= JENDELA_JAM_MS) {
    restartJamIni = 0;
    jendelaMulaiMs = sekarang;
    if (keadaan == JATAH_HABIS) {
      keadaan = NORMAL;
    }
  }

  switch (keadaan) {
    case NORMAL: {
      if (sekarang - cekTerakhirMs >= INTERVAL_CEK_MS) {
        cekTerakhirMs = sekarang;
        wifiNormal = jaringanSehat();
        if (wifiNormal) {
          gagalBeruntun = 0;
        } else {
          gagalBeruntun++;
          // Router mungkin baru boot / WiFi lepas: coba
          // sambung ulang dulu sebelum vonis hang
          if (WiFi.status() != WL_CONNECTED) {
            sambungWifi();
          }
        }

        if (gagalBeruntun >= GAGAL_BERUNTUN) {
          if (restartJamIni < MAKS_RESTART_JAM) {
            // Vonis hang: putus daya router
            putusDayaRouter(true);
            keadaan = PUTUS_DAYA;
            keadaanMulaiMs = sekarang;
            gagalBeruntun = 0;
            tampilkan("HANG! PUTUS");
          } else {
            // Jatah habis: berhenti, jangan restart terus.
            // Kemungkinan gangguan provider / router rusak.
            keadaan = JATAH_HABIS;
            tampilkan("JATAH HABIS");
            bunyiBuzzer(3, 300);
          }
        }
      }
      digitalWrite(PIN_LED_HIJAU, wifiNormal ? HIGH : LOW);
      digitalWrite(PIN_LED_MERAH, wifiNormal ? LOW : HIGH);
      if (keadaan == NORMAL) {
        tampilkan(wifiNormal ? "WIFI OK" : "MENGECEK");
      }
      break;
    }

    case PUTUS_DAYA: {
      digitalWrite(PIN_LED_HIJAU, LOW);
      digitalWrite(PIN_LED_MERAH, HIGH);
      if (sekarang - keadaanMulaiMs >= PUTUS_DAYA_MS) {
        putusDayaRouter(false);  // daya kembali, router boot
        jumlahRestart++;
        restartJamIni++;
        keadaan = TUNGGU_BOOT;
        keadaanMulaiMs = sekarang;
        tampilkan("BOOT ULANG");
        bunyiBuzzer(1, 200);
      }
      break;
    }

    case TUNGGU_BOOT: {
      // Jangan cek dulu: router butuh waktu boot + WiFi naik
      digitalWrite(PIN_LED_MERAH, (sekarang / 500) % 2 ? HIGH : LOW);
      if (sekarang - keadaanMulaiMs >= TUNGGU_BOOT_MS) {
        sambungWifi();
        gagalBeruntun = 0;
        cekTerakhirMs = sekarang;
        keadaan = NORMAL;
        tampilkan("MENGECEK");
      }
      break;
    }

    case JATAH_HABIS: {
      // Diam + LED merah berkedip. Pulih sendiri sesudah
      // jendela 1 jam, atau tekan tombol reset jatah.
      digitalWrite(PIN_LED_HIJAU, LOW);
      digitalWrite(PIN_LED_MERAH, (sekarang / 250) % 2 ? HIGH : LOW);
      break;
    }
  }

  delay(50);
}

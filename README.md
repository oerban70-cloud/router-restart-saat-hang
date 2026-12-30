# Router Restart Sendiri Saat Hang — ESP32 + Relay

Router WiFi rumah hang tengah malam, WiFi tersambung tapi
tidak ada internet, dan cara sembuhnya cabut-colok adaptor
manual? Alat ini melakukannya sendiri: ESP32 ikut WiFi
router, mengecek koneksi tiap 30 detik, dan bila gagal
3 kali beruntun relay memutus kabel positif adaptor DC
router selama 10 detik. Router boot ulang, WiFi kembali
tanpa ada orang di rumah.

Video YouTube (Short): https://youtube.com/shorts/GVqS-ihHuK8
Video tutorial lengkap: https://www.youtube.com/watch?v=Bwxc54-v-nE
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

1. ESP32 dengan daya adaptor 5V **terpisah** bergabung ke
   WiFi router yang diawasi (isi `WIFI_SSID` dan
   `WIFI_PASSWORD` di sketch).
2. Tiap 30 detik ESP32 mengecek status WiFi + koneksi TCP
   ke server DNS internet 1.1.1.1 port 53.
3. Gagal 3 kali beruntun = router dianggap hang. Relay
   energize, kontak COM-NC membuka, daya router putus
   10 detik, lalu menyambung lagi.
4. ESP32 menunggu 2 menit (router boot) sebelum cek lagi.
5. Maksimal 3 restart per jam. Sesudah itu alat berhenti
   dan buzzer berbunyi — kemungkinan gangguan provider
   atau router rusak, yang tidak sembuh dengan restart.
   Tombol reset jatah mengembalikan jatah restart manual.

Kontak yang dipakai **COM-NC** (normally closed): saat
ESP32 mati atau relay tidak aktif, adaptor tetap
tersambung ke router seperti tanpa alat. Kegagalan alat
tidak mematikan router.

## Jujur dulu

- Alat ini restart router yang hang, **bukan** memperbaiki
  gangguan internet dari provider.
- Relay hanya dipasang seri di kabel **DC tegangan
  rendah** adaptor router (5/9/12V sesuai adaptornya).
  Cek tegangan + polaritas sebelum memotong kabel.
  **Jangan potong kabel PLN 220V.**
- GND router terpisah dari GND ESP32 (isolasi relay).
- Belum dites fisik oleh pembuat video; angka di video
  adalah contoh skenario. Uji dulu di router cadangan.

## Wiring

| Dari | Ke | Catatan |
|---|---|---|
| Adaptor 5V terpisah + | ESP32 VIN | daya ESP32, jangan lewat relay |
| Adaptor 5V terpisah GND | GND bersama | |
| OLED VCC | ESP32 3V3 | SSD1306 0x3C |
| OLED SDA / SCL | GPIO21 / GPIO22 | I2C |
| Relay IN | GPIO12 | modul relay 1 channel aktif LOW |
| Relay VCC / GND | 5V / GND | |
| Adaptor DC router + | Relay COM | kabel positif dipotong, seri relay |
| Relay NC | Router +DC in | NC = tersambung saat relay lepas |
| Relay NO | — | tidak dipakai |
| Adaptor DC router − | Router −DC in | langsung, terpisah dari GND ESP32 |
| Buzzer aktif 5V + | 5V | |
| Buzzer − | Kolektor 2N2222 | emitor ke GND, basis GPIO13 lewat 1k |
| LED merah | GPIO25 lewat 220 ohm | hang / jatah habis |
| LED hijau | GPIO26 lewat 220 ohm | WiFi normal |
| Tombol reset jatah | GPIO32 ke GND | pull-up internal |

Skema lengkap: `schematic.png`.

## Compile terverifikasi

arduino-cli 1.6.0, FQBN `esp32:esp32:esp32`, core ESP32
4.0.0, library Adafruit SSD1306 + GFX + BusIO (ZIP di
folder `libraries/`).

- Sketch: 980.149 byte (74% dari 1.310.720)
- Variabel global: 51.248 byte (15% dari 327.680)

## Konfigurasi di sketch

`WIFI_SSID`, `WIFI_PASSWORD`, `INTERVAL_CEK_MS` (30 dtk),
`GAGAL_BERUNTUN` (3), `PUTUS_DAYA_MS` (10 dtk),
`TUNGGU_BOOT_MS` (2 mnt), `MAKS_RESTART_JAM` (3).
Router yang boot-nya lambat: naikkan `TUNGGU_BOOT_MS`.

Lisensi: MIT.

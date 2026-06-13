# WiFi RSSI Konum Bulucu (ESP32-S3, ESP-IDF)

Yakındaki WiFi router'larını tarar ve her biri için şunları yazdırır:

- **SSID** — ağ adı
- **BSSID** — router'ın MAC adresi
- **RSSI** — dBm cinsinden sinyal gücü (taramalar arası yumuşatılmış)
- **Tahmini mesafe** (metre)

Konumu bilinen 3 veya daha fazla router ("çapa" / anchor) varsa,
trilaterasyon ile ESP32'nin 2 boyutlu konumunu da tahmin eder.
Hiçbir router'a bağlanmak gerekmez — tarama tek başına tüm veriyi sağlar.

## Derleme ve yükleme

"ESP-IDF 6.0 PowerShell" terminalini açın (veya
`C:\Espressif\tools\Microsoft.v6.0.1.PowerShell_profile.ps1` dosyasını
dot-source edin), sonra:

```powershell
cd d:\wifi-esp32
idf.py set-target esp32s3   # sadece ilk seferde
idf.py build
idf.py -p COMx flash monitor   # COMx yerine kendi portunuzu yazın
```

Portunuzu `Get-WmiObject Win32_SerialPort | Select Name,DeviceID` komutuyla
veya Aygıt Yöneticisi'nden bulabilirsiniz.

## Mesafe tahmini nasıl çalışıyor

`main/main.c` içindeki log-mesafe yol kaybı (path loss) modeli:

```
mesafe = 10 ^ ((RSSI_AT_1M - rssi) / (10 * PATH_LOSS_EXPONENT))
```

Ortamınıza göre kalibre edilmesi gereken iki sabit var:

- `RSSI_AT_1M` (varsayılan −40 dBm): ESP32'yi router'dan tam 1 m uzakta
  tutun ve ekrana yazılan yumuşatılmış dBm değerini okuyun; bu değeri kullanın.
- `PATH_LOSS_EXPONENT` (varsayılan 2.7): 2.0 = açık alan, 3.0–3.5 = duvarlı
  iç mekan. Yazdırılan mesafeler 2 m / 4 m / 8 m'de gerçeğe uyana kadar ayarlayın.

## Trilaterasyonu kurma

1. Programı bir kez yükleyip çalıştırın; tarama tablosundan router'larınızın
   BSSID'lerini (MAC adreslerini) not edin.
2. Her router'ın konumunu kendi koordinat sisteminizde metre cinsinden ölçün
   (örn. odanın bir köşesi = orijin).
3. `main/main.c` içindeki `ANCHORS[]` dizisini doldurun ve yeniden derleyin.

Bir taramada en az 3 çapa görünür olduğunda firmware
`Estimated position: x=... y=...` satırını yazdırır.

## Doğruluk beklentileri

RSSI; çoklu yol yansımaları, hareket eden insanlar ve anten yönü nedeniyle
±5 dBm veya daha fazla dalgalanır. Bu yüzden iç mekanda **2–5 m doğruluk**
bekleyin — "hangi odadayım" sorusuna yeter, santimetre hassasiyetine yetmez.
İyileştirmek için:

- Daha fazla taramayı ortalayın (`RSSI_EMA_ALPHA` değerini düşürün).
- 3'ten fazla çapa kullanın; çözücü görünen tüm çapaları kullanır.
- Ciddi doğruluk için **WiFi FTM (RTT)** düşünün — ESP32-S3 destekliyor
  (`esp_wifi_ftm_initiate_session`); sinyal gücü yerine gidiş-dönüş süresini
  ölçer (~1–2 m), ancak FTM destekleyen router'lar gerektirir. Alternatif:
  **parmak izi (fingerprinting)** yöntemi — bilinen noktalarda RSSI
  imzalarını kaydedin ve çalışma sırasında bunlarla eşleştirin.

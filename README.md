# WiFi RSSI Konum Bulucu (ESP32-S3, ESP-IDF)

Yakındaki WiFi router'larını tarar ve her biri için şunları yazdırır:

- **SSID** — ağ adı
- **BSSID** — router'ın MAC adresi
- **RSSI** — dBm cinsinden sinyal gücü (taramalar arası yumuşatılmış)
- **Tahmini mesafe** (metre)

Cihaz **APSTA modunda** çalışır: kendi WiFi ağını (`ESP32-Konum`) açar ve
üzerinde bir **web arayüzü** sunar; aynı anda çevreyi tarar. Telefon veya
bilgisayardan bu ağa bağlanıp tarayıcıdan canlı veriyi görür, mesafe
kalibrasyonunu buradan yaparsınız. Hiçbir dış router'a bağlanmak gerekmez.

## Web arayüzü ile kullanım

1. Cihazı yükleyip çalıştırın (`idf.py -p COMx flash monitor`).
2. Telefon/bilgisayarınızdan **ESP32-Konum** WiFi ağına bağlanın
   (şifre **12345678**).
3. Tarayıcıdan **http://192.168.4.1** adresini açın.
4. Çevredeki ağların SSID, MAC, dBm (min..max aralığı), kanal ve tahmini
   mesafesi canlı olarak listelenir.

### 10 saniyelik kalibrasyon

Sinyal gücü aynı noktada bile dalgalandığı için kalibrasyon bir aralık toplar:

1. Tablodan bir ağın yanındaki **Seç** düğmesine basın.
2. O ağa olan gerçek mesafenizi metre olarak girin.
3. **Ölçümü Başlat (10 sn)**'a basın ve 10 sn aynı noktada durun — cihaz
   o süre boyunca hızlı tarama yapıp dBm örneklerini toplar, min/maks/ortalama
   aralığını gösterir.
4. Başka bir mesafeye geçip (örn. 1 m → 2 m → 4 m) tekrarlayın.
5. En az 2 farklı mesafe ölçüldüğünde `RSSI@1m` ve `n` (yol kaybı üssü)
   doğrusal regresyonla otomatik güncellenir; tüm mesafe tahminleri anında
   düzelir. **Noktaları Sıfırla** ile baştan başlayabilirsiniz.

Konumu bilinen 3 veya daha fazla router ("çapa" / anchor) `main.c` içindeki
`ANCHORS[]` dizisine girilirse, kalibre edilmiş modelle trilaterasyon yapıp
2 boyutlu konumu seri monitöre yazdırır.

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

## Lisans

MIT, bkz. [LICENSE](LICENSE).

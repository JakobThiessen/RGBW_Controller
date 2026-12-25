# RGBW Controller – Matter over Thread Firmware (ESP32-H2)

Firmware für `hardware/RGBW_MatterThread` (ESP32-H2-SuperMini). Gebaut mit **esp-matter release/v1.5** und
**ESP-IDF v5.5.x** unter **WSL2 (Ubuntu 24.04)**. Das Projekt liegt hier (Windows), die Toolchain und das
Build-Verzeichnis in WSL (`~/esp/...`).

## Pinbelegung (aus dem KiCad-Schaltplan)

| Funktion | Netz | GPIO | Bemerkung |
|---|---|---|---|
| Rot | `R_PIN` | IO10 | PWM → Q (IRFU3710, low-side) |
| Grün | `G_PIN` | IO11 | PWM |
| Blau | `B_PIN` | IO12 | PWM |
| Weiß | `W_PIN` | IO14 | PWM |
| Eingang 1 | `IN_1_PIN` | IO5 | digital |
| Eingang 2 | `IN_2_PIN` | IO4 | digital |
| Strommessung | `ADC_CH0` | IO1 (ADC1_CH0) | INA186A1 (Gain 25) + 10 mΩ Shunt → 0,25 V/A, Vollausschlag ≈ 10 A |
| Versorgungsspannung | – | IO3 (ADC1_CH2) | Teiler 91 k (oben) / 10 k (unten), messbar bis ≈ 28 V; 100 nF am Pin empfohlen |
| BOOT-Taster | – | IO9 | kurz = Licht an/aus, 5 s = Factory Reset |

Änderungen an Pins: `rgbw_controller/main/board_pins.h`.

## Matter-Geräte (Endpoints)

| EP | Gerätetyp | Funktion |
|---|---|---|
| 0 | Root Node | – |
| 1 | Extended Color Light | An/Aus, Helligkeit, Farbe (HS/XY), Farbtemperatur. RGB-Anteil wird per „White Extraction" auf den W-Kanal gelegt; reine Farbtemperatur → nur W-Kanal |
| 2 | Contact Sensor | Eingang IN1 (entprellt, `StateValue = true` wenn Eingang aktiv) |
| 3 | Contact Sensor | Eingang IN2 |
| 4 | Electrical Sensor | `ActiveCurrent`, `Voltage`, `ActivePower` (DC) und `CumulativeEnergyImported` (Verbrauchszähler) |
| 5 | On/Off Plug-in Unit | Thread-Rolle: an = Router, aus = End Device (Standard, `CONFIG_RGBW_THREAD_ROUTER`). Wirkt sofort und bleibt gespeichert |
| 6 | On/Off Plug-in Unit | Neustart: Einschalten startet das Gerät neu, der Schalter springt zurück |

In Home Assistant heißen die beiden Schalter zunächst „Schalter (5)“ und „Schalter (6)“ und können dort umbenannt werden.

Status-LED: Nach dem Start blinken die LEDs des SuperMini 5 s lang blau und zeigen die Thread-Rolle:
langsam (1 Hz) = End Device, schnell (5 Hz) = Router.

Strom-Nullpunkt: wird bei jedem Start gemessen, solange die LEDs aus sind (`CONFIG_RGBW_CURRENT_AUTO_OFFSET`).
Der Verbrauchszähler wird alle 10 Minuten (`CONFIG_RGBW_ENERGY_SAVE_MIN`) und vor jedem Software-Neustart im NVS
gespeichert; bei Stromausfall fehlen höchstens die letzten 10 Minuten.

Konfigurierbar über `idf.py menuconfig` → *RGBW Controller* (PWM-Frequenz, Gamma, Invertierung,
aktiver Pegel/Pull-Up der Eingänge, Shunt/Gain/Offset, Spannungsteiler, Thread-Rolle, Reporting-Deadband).

> Annahme: „2 Pins, die über Eingang gesteuert werden" = zwei digitale Eingänge, deren Zustand in Matter
> gemeldet wird. Standard: aktiver Pegel = HIGH, kein interner Pull (`CONFIG_RGBW_INPUT_ACTIVE_LEVEL`).

## Einrichtung (einmalig, WSL)

```bash
# ESP-IDF v5.5.x liegt unter ~/esp/esp-idf, esp-matter wird nach ~/esp/esp-matter geklont
cd ~/esp
git clone --depth 1 -b release/v1.5 https://github.com/espressif/esp-matter.git
cd esp-matter && git submodule update --init --depth 1
cd connectedhomeip/connectedhomeip && ./scripts/checkout_submodules.py --shallow --platform esp32 linux
cd ../.. && ./install.sh
```

## Bauen

```bash
cd /mnt/d/Proj/RGBW_Controller/software/Matter
./scripts/build.sh            # idf.py build; Binaries landen in software/Matter/out
./scripts/build.sh menuconfig # Konfiguration
```

## Factory-Daten (eigener QR-Code pro Gerät)

```bash
./scripts/gen_factory.sh 1   # erzeugt factory/fff2_8302/<uuid>/ mit Partition, QR-PNG und Codes
```

Pro Gerät: eigener Passcode + Discriminator, DAC (aus dem Test-PAI des SDK, VID 0xFFF2/PID 0x8302, nicht zertifiziert).
Der Ordner `factory/` enthält private Schlüssel und ist per `.gitignore` ausgeschlossen. Die Firmware liest die Daten
aus der Partition `fctry` (0x3E0000).

## Flashen (Windows, ohne usbipd)

Der H2 hängt per USB-Serial/JTAG an Windows. `pip install esptool`, dann entweder

**a) ein einziges Komplett-Image ab Adresse 0x0** (Bootloader + Partitionen + App + Factory):

```bash
./scripts/make_image.sh            # WSL -> out/rgbw_controller_full_<uuid>.bin (4 MB)
```
```powershell
python -m esptool --chip esp32h2 -p COM5 write_flash 0x0 out\rgbw_controller_full_<uuid>.bin
```

**b) einzelne Teile** (App-Update ohne Factory-Daten zu überschreiben):

```powershell
.\scripts\flash.ps1 -Port COM5            # Bootloader, Partitionstabelle, App
.\scripts\flash_factory.ps1 -Port COM5    # nur Factory-Partition
```

Hinweis: Das Komplett-Image überschreibt alles (auch Thread-/Matter-Pairing in `nvs`). Falls der H2 nicht in den
Download-Modus kommt: BOOT (IO9) gedrückt halten und kurz Reset/USB neu stecken.

## Commissioning

Kein Wi-Fi: Das Gerät kommt per **BLE** ins Commissioning und tritt dann einem **Thread-Netzwerk** bei
(Thread Border Router nötig, z. B. Apple TV/HomePod, Google Nest Hub, SkyConnect/HA OTBR).
Ohne Factory-Partition lässt sich das Gerät nicht koppeln: Passcode, Discriminator und Zertifikate kommen aus `fctry`.
Mit `gen_factory.sh` hat jedes Gerät eigene Codes (QR-PNG im Factory-Ordner). Die
[Releases](https://github.com/JakobThiessen/RGBW_Controller/releases) enthalten zusätzlich eine öffentliche Factory-Datei samt QR-Code.
Test-VID/PID `0xFFF2/0x8302`; für den Produktiveinsatz wären eigene, zertifizierte Attestation-Daten nötig.

## Dateien

- `rgbw_controller/` – ESP-IDF-Projekt
  - `main/app_main.cpp` – Node, Endpoints, Thread/Matter-Start
  - `main/rgbw_driver.*` – LEDC-PWM, Farbumrechnung (HSV/XY/CT → R,G,B,W), Gamma
  - `main/inputs.*` – IN1/IN2 Entprellung + Matter-Update
  - `main/current_sense.*` – ADC (kalibriert), INA186 → mA, Spannung, Leistung, Energiezähler
  - `main/status_led.*` – Boot-Anzeige der Thread-Rolle
  - `main/system_ctrl.*` – Schalter für Thread-Rolle und Neustart
  - `main/app_driver.cpp` – Attribut-Callback, BOOT-Taster
- `scripts/` – `env.sh`, `build.sh`, `gen_sdkconfig.sh`, `flash.ps1`

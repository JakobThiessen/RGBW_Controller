# RGBW Controller

<p align="center">
  <a href="https://x.com/JakobThiessen"><img src="https://img.shields.io/badge/X-Follow-000000?style=for-the-badge&logo=x&logoColor=white" alt="X"></a>
  <a href="https://www.linkedin.com/in/jakob-thie%C3%9Fen-06369038a"><img src="https://img.shields.io/badge/LinkedIn-Profile-blue?style=for-the-badge" alt="LinkedIn"></a>
  <a href="https://github.com/JakobThiessen/RGBW_Controller/releases/latest"><img src="https://img.shields.io/github/v/release/JakobThiessen/RGBW_Controller?sort=semver&label=release&style=for-the-badge" alt="Release"></a>
  <a href="https://github.com/JakobThiessen/RGBW_Controller/releases"><img src="https://img.shields.io/github/downloads/JakobThiessen/RGBW_Controller/total?style=for-the-badge" alt="Downloads"></a>
  <a href="https://github.com/JakobThiessen/RGBW_Controller"><img src="https://img.shields.io/endpoint?url=https%3A%2F%2Fraw.githubusercontent.com%2FJakobThiessen%2FRGBW_Controller%2Ftraffic-data%2Fbadge-clones.json&style=for-the-badge" alt="Clones"></a>
  <a href="https://github.com/JakobThiessen/RGBW_Controller/commits/master"><img src="https://img.shields.io/github/last-commit/JakobThiessen/RGBW_Controller?style=for-the-badge" alt="Last commit"></a>
  <a href="https://github.com/JakobThiessen/RGBW_Controller/stargazers"><img src="https://img.shields.io/github/stars/JakobThiessen/RGBW_Controller?style=for-the-badge" alt="Stars"></a>
  <a href="https://github.com/JakobThiessen/RGBW_Controller/issues"><img src="https://img.shields.io/github/issues/JakobThiessen/RGBW_Controller?style=for-the-badge" alt="Issues"></a>
  <img src="https://img.shields.io/badge/Platform-ESP32--H2-E7352C?style=for-the-badge&logo=espressif&logoColor=white" alt="ESP32-H2">
  <img src="https://img.shields.io/badge/Matter-over%20Thread-6E56CF?style=for-the-badge" alt="Matter over Thread">
  <a href="hardware/RGBW_MatterThread"><img src="https://img.shields.io/badge/KiCad-10-314CB0?style=for-the-badge&logo=kicad&logoColor=white" alt="KiCad 10"></a>
</p>

RGBW-LED-Controller mit **Matter over Thread** auf Basis eines ESP32-H2-SuperMini.

| Oberseite | Unterseite |
|:---:|:---:|
| ![Platine von oben](pict/rgbw_matter_top.png) | ![Platine von unten](pict/rgbw_matter_bot.png) |

## Funktionen

- 4 PWM-Ausgänge (R, G, B, W), Low-Side geschaltet mit MOSFETs
- 2 digitale Eingänge, in Matter als Kontaktsensoren gemeldet
- Messung von Strom (INA186 + 10 mΩ Shunt) und Versorgungsspannung, daraus Leistung und Energie
- Spannungsversorgung über RECOM R-78E5.0 Schaltregler
- Platinengröße ca. 45 × 32 mm

> **Versorgungsspannung: maximal 24 V DC.**

## Matter

| Kennung | Wert |
|---|---|
| Vendor ID (VID) | `0xFFF2` |
| Product ID (PID) | `0x8302` |

Die VID ist eine Test-ID, das Gerät ist nicht zertifiziert.

## Anschlüsse (Klemme J1)

| Pin | Signal | ESP32-H2 | Beschreibung |
|---:|---|---|---|
| 1 | GND | – | Masse der Versorgung |
| 2 | V+ | IO3 (Messung) | Versorgung, **max. 24 V** |
| 3 | W | IO14 | Ausgang Weiß (PWM, schaltet nach GND) |
| 4 | B | IO12 | Ausgang Blau |
| 5 | G | IO11 | Ausgang Grün |
| 6 | R | IO10 | Ausgang Rot |
| 7 | IN1 | IO5 | Digitaler Eingang 1 (10 kΩ Vorwiderstand, 3,6-V-Zener) |
| 8 | IN2 | IO4 | Digitaler Eingang 2 (wie IN1) |

Der LED-Streifen wird mit seinem gemeinsamen Plus an V+ angeschlossen, die Farbkanäle an R, G, B und W.
Intern: IO1 misst den Strom, der BOOT-Taster (IO9) schaltet kurz gedrückt das Licht, 5 s gedrückt setzt er das Gerät zurück.

## Home Assistant

<img src="pict/ha_kachel.png" width="420" alt="RGBW Controller in Home Assistant">

Die wichtigsten Entitäten (Namen wie nach dem Einbinden):

| Entität | Funktion |
|---|---|
| Leuchte (1) | Ein/Aus, Helligkeit, Farbe, Farbtemperatur |
| Tür (2), Tür (3) | Zustand von IN1 und IN2 |
| Spannung | Versorgungsspannung |
| Wirkstrom | Stromaufnahme |
| Leistung | Aktuelle Leistung |
| Energie | Verbrauchszähler in kWh |
| Schalter (5) | Thread-Rolle: an = Router, aus = End Device |
| Schalter (6) | Neustart des Geräts |
| Thread-Routing-Rolle | Aktuelle Rolle im Thread-Netz (Diagnose) |

Die Namen lassen sich in Home Assistant frei ändern.

Pinbelegung, Matter-Endpoints, Bauen und Flashen: [Firmware-Dokumentation](software/Matter/README.md)

## Ordner

| Ordner | Inhalt |
|---|---|
| [hardware/RGBW_MatterThread](hardware/RGBW_MatterThread) | Aktuelles Design (KiCad 10): Projekt, [Schaltplan als PDF](hardware/RGBW_MatterThread/main.pdf), [Gerber-Daten](hardware/RGBW_MatterThread/gerber.zip), STEP-Modell |
| [hardware/eagle](hardware/eagle) | Frühere Versionen (Eagle) |
| [software/Matter](software/Matter) | Firmware (ESP-IDF, esp-matter) |
| [pict](pict) | Bilder des aktuellen Designs |

## Frühere Versionen (Eagle)

### SMD-FET

<p float="left">
  <img src="hardware/eagle/eagleUp/main_SMD_FET_a.png" width="400" />
  <img src="hardware/eagle/eagleUp/main_SMD_FET_b.png" width="400" />
</p>

| Oberseite | Unterseite |
|:---:|:---:|
| ![SMD-FET oben](hardware/eagle/eagleUp/main_SMD_FET_top.png) | ![SMD-FET unten](hardware/eagle/eagleUp/main_SMD_FET_bot.png) |

### Version mit PCA9685

4 x Input, 2 x RGBW, 1 x 1-Wire

![PCA9685](<hardware/eagle/eagleUp/main_PCA9685 v2.png>)
![PCA9685 3D](hardware/eagle/eagleUp/main_PCA9685_a.png)

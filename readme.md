# RGBW Controller

RGBW-LED-Controller mit **Matter over Thread** auf Basis eines ESP32-H2-SuperMini.

| Oberseite | Unterseite |
|:---:|:---:|
| ![Platine von oben](pict/rgbw_matter_top.png) | ![Platine von unten](pict/rgbw_matter_bo.png) |

## Funktionen

- 4 PWM-Ausgänge (R, G, B, W), Low-Side geschaltet mit MOSFETs
- 2 digitale Eingänge, in Matter als Kontaktsensoren gemeldet
- Messung von Strom (INA186 + 10 mΩ Shunt) und Versorgungsspannung, daraus Leistung und Energie
- Spannungsversorgung über RECOM R-78E Schaltregler

Pinbelegung, Matter-Endpoints, Bauen und Flashen: [Firmware-Dokumentation](software/Matter/README.md)

## Ordner

| Ordner | Inhalt |
|---|---|
| [hardware/RGBW_MatterThread](hardware/RGBW_MatterThread) | Aktuelles Design (KiCad 10): Projekt, [Schaltplan als PDF](hardware/RGBW_MatterThread/main.pdf), STEP-Modell |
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

# RFID zámek (Arduino Mega + Safari)

[English version](README.en.md)

RFID karta + PIN, servo SG90, 8x8 displej MAX7219, buzzer, LED a klávesnice 4x4.

## Zapojení

| Součástka | Piny na Arduino Mega |
|---|---|
| RC522 | 3.3V, GND, RST 5, SDA 53, SCK 52, MOSI 51, MISO 50 |
| MAX7219 | 5V, GND, DIN 22, CS 23, CLK 24 |
| Servo SG90 | hnědý GND, červený 5V, oranžový 9 |
| Buzzer | 6, GND |
| LED zelená / červená | 30 / 31 přes 220 Ω, GND |
| Klávesnice R1-R4 | 32-35 |
| Klávesnice C1-C4 | 36-39 |
| Enkodér KY-040 | GND, + 5V, SW 4, DT 3, CLK 2 |

Pokud čísla kláves nesedí, uprav ve funkci `scanKeys()` řádek s `found =`.

## Spuštění

1. V Arduino IDE nainstaluj knihovny **MFRC522** a **Servo**.
2. Nahraj `rfid_lock.ino` (deska Arduino Mega).
3. Spusť `python3 bridge.py` (macOS).
4. Otevři http://localhost:8000.

Klávesnici, enkodér a vánoční téma zapneš nebo vypneš na stránce v části **Nastavení** (aspoň jeden vstup musí zůstat zapnutý).

Enkodér je druhá možnost k PINu: 4 hodnoty 0-99, každou vybereš otáčením a potvrdíš stiskem (počítá se od nuly). Při odemykání stačí trefit každou na ±5. Karta může mít PIN, kód enkodéru, nebo obojí; k otevření stačí jeden.

Při vypnutí vstupu se stránka zeptá, jestli smazat všechny karty, nebo jen kódy toho vstupu. Mazací kombinace funguje jen z klávesnice.

## Ochrana proti narušení

Protáhni drát z **A0** podél kabelů (nebo přes spínač víka) do **GND**. Přerušení smyčky nebo odpojení RFID čtečky spustí alarm: servo se neotevře, dokud na stránce neklikneš na **Resetovat alarm**. Alarm přežije i vypnutí.

Odpojení displeje, serva, klávesnice, buzzeru nebo LED samo poznat nejde, jen pokud tím přerušíš smyčku.

## Ovládání

- Registrace: karta, PIN (4-8 kláves), stejná karta.
- Vstup: karta, PIN.
- Smazání všech karet: S1, S16, S1, S16, S1.

Karty a PINy se ukládají jen v prohlížeči (localStorage). Projekt je na hraní, ne jako skutečné zabezpečení.

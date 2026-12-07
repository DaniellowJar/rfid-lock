# RFID lock (Arduino Mega + Safari)

[Česká verze](README.md)

An RFID card + PIN lock with an SG90 servo, a MAX7219 8x8 LED matrix, a buzzer, two LEDs and a 4x4 keypad.
Safari cannot access USB serial, so a small Python script (`bridge.py`) connects the Arduino to the web page.
The web page and the code comments are in Czech.

## Wiring

| Part | Arduino Mega pins |
|---|---|
| RC522 reader | **3.3V** (not 5V), GND, RST 5, SDA 53, SCK 52, MOSI 51, MISO 50 |
| MAX7219 matrix | 5V, GND, DIN 22, CS 23, CLK 24 |
| SG90 servo | brown GND, red 5V, orange 9 |
| Buzzer | 6, GND |
| Green / red LED | 30 / 31 through 220 Ω, GND |
| Keypad R1-R4 | 32-35 |
| Keypad C1-C4 | 36-39 |

If the key numbers are wrong, edit the `found =` line in `scanKeys()`.

## Running it

1. Install the **MFRC522** and **Servo** libraries in the Arduino IDE.
2. Upload `rfid_lock.ino` (board: Arduino Mega). The sketch must be in a folder named `rfid_lock`.
3. Run `python3 bridge.py` (macOS).
4. Open http://localhost:8000.

## Tamper protection

Run a wire from **A0** along the cables (or through a lid switch) to **GND**. Breaking this loop or disconnecting the RFID reader raises an alarm: the servo will not open until you click **Resetovat alarm** (reset alarm) on the page. The alarm survives power cycles.

Unplugging the display, servo, keypad, buzzer or LEDs cannot be detected by itself, only if it also breaks the loop.

## Settings

At the top of `rfid_lock.ino`, then upload again:

- `CHRISTMAS_THEME`: `true` shows the Christmas animations, `false` turns them off.
- `HLASITOST`: buzzer volume (1 = quietest).

## Usage

- **Register:** tap a card, enter a PIN (4-8 keys), tap the same card again.
- **Unlock:** tap a card, then enter its PIN.
- **Erase all cards:** press S1, S16, S1, S16, S1.

Cards and PINs are stored only in the browser (localStorage). This is a hobby project, not real security.

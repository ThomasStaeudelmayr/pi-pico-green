<img src="assets/img_016.JPG" width="500">

# Pi Pico Green – Automatic Plant Watering System

A Raspberry Pi Pico–based watering controller that dispenses a precise daily volume of water with a peristaltic pump.

Instead of a moisture sensor, the system uses a DS3231 real-time clock (RTC) to decide when to water. That avoids sensor corrosion, unreliable readings and frequent recalibration.

## Features

- Daily water volume, configurable in 10 ml steps (0–1000 ml)
- Up to four watering sessions per day, chosen from eight preset schedules
- Battery-backed RTC (DS3231), so the time survives power cuts
- Settings stored in flash (EEPROM emulation) and restored on boot
- Manual "water now" button, active while held
- Display sleep after 20 s on the home screen, woken by any input
- Automatic return to the home screen after 10 s of inactivity in a menu

## Hardware

### Pinout (Raspberry Pi Pico)

| Function       | GPIO | Notes                                      |
| -------------- | ---- | ------------------------------------------ |
| TFT CS         | 17   | ST7789 chip select                         |
| TFT DC         | 20   | Data / command                             |
| TFT RST        | 16   | Reset                                      |
| TFT backlight  | 22   | HIGH = on                                  |
| Pump enable    | 2    | Switches the pump driver (see Parts)       |
| Manual button  | 21   | Active LOW, internal pull-up               |
| Encoder DT     | 6    | Internal pull-up                           |
| Encoder CLK    | 14   | Internal pull-up, interrupt on rising edge |
| Encoder button | 10   | Active LOW, internal pull-up               |
| I²C SDA (RTC)  | 12   | DS3231                                     |
| I²C SCL (RTC)  | 13   | DS3231                                     |

### Pump

The pump is a peristaltic pump. Its flow rate depends on the supply voltage and on the tubing, so it must be calibrated after installation (see [Calibration](#calibration)).

---

## Parts list

| Part                                  | Qty | Order no.        | Distributor |
| ------------------------------------- | --- | ---------------- | ----------- |
| Raspberry Pi Pico                     | 1   | B09KVB8LVR       | Amazon      |
| Peristaltic pump                      | 1   | B0F99R69CF       | Amazon      |
| USB-C PD trigger board (12 V)         | 1   | B0DGXHN5CT       | Amazon      |
| DS3231 RTC module with battery holder | 1   | B0FN3Z58LH       | Amazon      |
| ST7789 display, 240 × 280             | 1   | B0D5Y6MTY7       | Amazon      |
| Rotary encoder with push button       | 1   | 737-7767         | RS          |
| Push button TL1100F260Q               | 1   | EG5992-ND        | Digikey     |
| MOSFET AO3400A                        | 1   | AO3400A          | Reichelt    |
| Schottky diode S1M                    | 1   | S1M              | Reichelt    |
| Dual diode BAS40-04                   | 1   | BAS40-04-7-F     | Reichelt    |
| LDO 3.3 V (LD1117S33)                 | 1   | 511-LD1117S33    | Mouser      |
| PCB terminal block WAGO 2601-3102     | 2   | 2601-3102        | Reichelt    |
| 2.54 mm pin socket                    | 2   | BKL 10120832     | Reichelt    |
| Resistor 10 kΩ, 0805                  | 5   | SPR-0805 10,0K   | Reichelt    |
| Resistor 4.7 kΩ, 0805                 | 2   | SPR-0805 4,70K   | Reichelt    |
| Resistor 1 kΩ, 0805                   | 2   | SPR-0805 1,00K   | Reichelt    |
| Capacitor 100 nF, 0805                | 3   | WAL 0805B104K500 | Reichelt    |

---

## Assembly

<img src="assets/img_006.JPG" width="500">

Desolder the RTC module and its battery holder from the breakout board. Mount the battery holder for a CR2032 coin cell.

<img src="assets/img_005.JPG" width="500">

The display must not touch the pins of the lower socket. Apply thick double-sided tape under the display to keep the clearance.

<img src="assets/img_001.JPG" width="500">

Glue the USB-C PD trigger board to the bottom of the housing and connect it to the PCB with soldered wires.

<img src="assets/img_002.JPG" width="500">

The housing has a narrow inlet for the USB-C cable.

<img src="assets/img_004.JPG" width="500">

Mount the pump with 12 mm M2.5 screws. Clip the wires into the terminal connectors.

<img src="assets/img_007.JPG" width="500">

Fit the top cover onto the PCB, screw it to the housing, then clip on the encoder knob and the push-button hood.

---

## Powering the board

The board is powered via the USB-PD trigger board. The USB-PD board must be set to the pump voltage. Use a USB-C power supply that can deliver the required voltage.

Some power supplies shut off when the current draw is too low. The pump draws enough current while running, but a very small load can still trigger this behavior.

I ored a 6V Pump so therefore I set the USB-PD Board to 5V but I recomend a 12V pump (not tested). 

---

## Firmware

### 1. Install the Arduino IDE and the board package

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) (2.x recommended).
2. Open **File → Preferences** and add this URL to *Additional boards manager URLs*:
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
3. Open **Tools → Board → Boards Manager**, search for **Raspberry Pi Pico/RP2040** (earlephilhower) and install it.

### 2. Install the libraries

Install these from the Library Manager:

- **Adafruit GFX Library**
- **Adafruit ST7789 Library** (installs with its dependencies)
- **RTClib** (Adafruit)

`SPI`, `Wire` and `EEPROM` come with the board package.

### 3. Open and build the sketch

1. Open `firmware/pi_pico_green_v4/pi_pico_green_v4.ino`. The Arduino IDE will load `logo.h` from the same folder.
2. Select **Tools → Board → Raspberry Pi Pico**.
3. Click **Verify**.

### 4. Flash the Pico

Connect the Pico with USB and click **Upload**.

If the upload does not start, put the Pico in bootloader mode manually:

1. Hold the **BOOTSEL** button while plugging in the USB cable.
2. A drive named `RPI-RP2` appears.
3. Copy the `.uf2` file from the sketch's build folder onto that drive. The Pico restarts automatically.

### Serial output

The firmware writes to the USB serial port at **9600 baud**. The only message is `Couldn't find RTC!` when the DS3231 is not detected.

---

## Operation

The rotary encoder controls the system. Pressing the encoder button moves to the next menu screen. Turning the knob changes the value on the active screen.

| Screen               | Shows                         | Turn the knob to…                                           |
| -------------------- | ----------------------------- | ----------------------------------------------------------- |
| **Home**             | Current time and daily volume | –                                                           |
| **Water per Day**    | Total daily volume (ml)       | Change in 10 ml steps                                       |
| **Set Hour**         | RTC hour                      | Change the hour                                             |
| **Set Minute**       | RTC minute                    | Change the minute                                           |
| **Set Water Hours**  | Watering times                | Choose one of eight schedules                               |
| **Water per Minute** | Pump rate (ml/min)            | Change in 10 ml steps; press the manual button to calibrate |

### Watering schedules

The daily volume is split evenly across the sessions of the chosen schedule. Watering starts at the top of each scheduled hour.

| Schedule | Times                      | Sessions |
| -------- | -------------------------- | -------- |
| 1        | 06:00                      | 1        |
| 2        | 08:00                      | 1        |
| 3        | 10:00                      | 1        |
| 4        | 12:00                      | 1        |
| 5        | 20:00                      | 1        |
| 6        | 10:00, 16:00               | 2        |
| 7        | 10:00, 12:00, 16:00        | 3        |
| 8        | 10:00, 11:00, 15:00, 18:00 | 4        |

**Example:** 100 ml per day with schedule 6 (10:00 and 16:00) → 50 ml at 10:00 and 50 ml at 16:00.

### Manual watering

Hold the dedicated button on the top of the device to dispense water. Water flows only while the button is held.

### Navigation timeouts

- In any menu, the device returns to the home screen after **10 s** without input. Any changes made on that screen are saved.
- On the home screen, the display turns off after **20 s** without input. Turning the knob or pressing any button wakes it.

---

## Calibration

<img src="assets/img_016.JPG" width="500">

The pump rate depends on the supply voltage and the tubing, so calibrate it once after installation. The default rate is **100 ml/min**.

1. Press the encoder knob until the **Water per Minute** screen shows up.
2. Place a measuring container under the tubing.
3. Press the **manual water button**. The pump runs for **60 seconds** and the display counts down.
4. Measure the volume that was dispensed, in ml.
5. Turn the knob to set the rate to the measured volume. The run lasts exactly 60 seconds, so the volume in ml equals the rate in ml/min. The knob steps in 10 ml, so round to the nearest 10 ml. For example, 118 ml measured → set 120 ml/min.
6. Press the encoder button to leave the screen. The rate is saved.

Repeat the calibration if the tubing, the pump or the supply voltage changes.

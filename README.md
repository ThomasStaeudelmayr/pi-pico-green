This Raspberry Pi Pico-powered watering system uses a peristaltic pump to deliver a precise daily volume of water to the grow area. By utilizing an onboard Real-Time Clock (RTC) instead of a moisture sensor, it completely bypasses common issues like sensor corrosion, unreliability, and frequent recalibration.

An OLED display and rotary encoder allow you to easily set your target milliliters per day and preferred watering times. For quick adjustments, a dedicated manual button on the PCB lets you dispense water on demand without disrupting the automated schedule. After a brief startup animation, the display shows the current time and daily volume, and you can push the encoder to cycle through the configuration menus.

## Menu Navigation and Parameters
<img src="assets\img_015.JPG" width="500">

Navigating the system is entirely handled by the rotary encoder. Pressing the encoder button cycles forward through the available menu screens, while rotating the knob adjusts the parameter on the active screen. 

- **Homescreen:** Current time and total water amount per day 
- **Set Water per Day:** Total amount of dispensed water volume per day 
- **Set Hour:** Alters the RTC set-hour
- **Set Minute:** Alters the RTC set-minute 
- **Set Water Hours:** Alters the time when the given water per day is dispensed Note that the daily water amount will be divided by the amount of water times. Example: Water per day 100ml / Watering hours 10/16 = 50ml at 10 am and 50ml at 4 pm 
- **Water per Minute:** The volume of water the pump dispenses in 60s (used for calibration) 

## Calibration
<img src="assets\img_016.JPG" width="500">
The amount of water the pump dispenses per minute is dependent on the supply voltage and the pump itself. To calibrate the watering system, you must go to the "Water per Minute" screen and press the manual-mode pushbutton. The pump will now run for exactly 60 seconds. After weighing the dispensed water and entering the volume via the rotary encoder, the device is calibrated.

## Powering the Board
The board must be powered with 12 V. A USB-PD trigger board is used. The USB-C power supply must be able to deliver 12 V. Note that some power supplies turn off the output because the current draw is too low.
The PD board is glued to the bottom of the housing and connected to the PCB with soldered wires.

## Parts List
| Part name              | Quantity | Order number | Distibuter |
| ---------------------- | -------- | ------------ | ---------- |
| Pi Pico                | 1        | B09KVB8LVR   | Amazon     |
| Peristaltic Pump       | 1        | B0F99R69CF   | Amazon     |
| USB-C PD Trigger Board | 1        | B0DGXHN5CT   | Amazon     |
| Rotary Encoder         | 1        |              |            |
| DS3231 + Batteryholder | 1        | B0FN3Z58LH   | Amazon     |
| Push Button            | 1        |              | Amazon     |
| ST7789 Display         | 1        | B0D5Y6MTY7   | Amazon     |
| ST7789 Display         | 1        | B0D5Y6MTY7   | Amazon     |
| Resistor 10k 0805      |          |              |            |
| Capacitor 100n 0805    |          |              |            |
| Connector              |          |              |            |
| MOSFET                 |          |              |            |
| LDO                    |          |              |            |
| 2,54 Pin-Socket        |          |              |            |
|                        |          |              |            |

## Uploading the Code
1. upload https://github.com/earlephilhower/arduino-pico u2f file
2. LCD
3. Upload 

## Assembly Instructions
<img src="assets\img_006.JPG" width="500">

backside pcb. The RTC3231 is desoldered from the devboard aswell as the battery holder. It fits a  standard 3031 Coin cell. 

<img src="assets\img_005.JPG" width="500">

The display must not have conact with the pins from the socket below. to keep the clarance i put some thick double sided tape underneath the display

<img src="assets\img_001.JPG" width="500">

USB-C PD triggerboard must be glued on the bottom.

<img src="assets\img_002.JPG" width="500">

The hpousing has a narrow inlet for usb-c cable

<img src="assets\img_004.JPG" width="500">
The pump gets installed using 12mm M2,5 screws. 
Wires get clipped into the connectors. 

<img src="assets\img_007.JPG" width="500">

The Top cover fits on the PCB. alter screwing it to the housing the Rotary encoder knob and the push button hood cliped on.




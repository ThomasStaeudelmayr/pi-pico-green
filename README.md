<img src="assets\DSCF5531.JPG" width="500">



### To Do's

- logo anpassen (Farben)

- leds verdrahten 

- led funktion überlegen

- water per minute testen 

- testen 

- button drucken/bestellen

- Fotos machen 

- Dokumentieren 

- water per minute ist auf 250 ml begrenzt? 

- water calibration testen + Zeit stoppen + abbrechen?

- 3d modell anpassen (m2,5 insterts)

- ev dc board erhöhen (schutz vor Wasser) + Wasserauslass (Fusion) 

- abstandsbolzen montieren 



This Raspberry Pi Pico-powered watering system uses a peristaltic pump to deliver a precise daily volume of water to the grow area. By utilizing an onboard Real-Time Clock (RTC) instead of a moisture sensor, it completely bypasses common issues like sensor corrosion, unreliability, and frequent recalibration.

An OLED display and rotary encoder allow you to easily set your target milliliters per day and preferred watering times. For quick adjustments, a dedicated manual button on the PCB lets you dispense water on demand without disrupting the automated schedule. After a brief startup animation, the display shows the current time and daily volume, and you can push the encoder to cycle through the configuration menus.

<<<<<<< HEAD

### Menu Navigation and Parameters

<img src="assets\Pasted image 20260609210717.png" width="400">
Navigating the system is entirely handled by the rotary encoder. Pressing the encoder button cycles forward through the available menu screens, while rotating the knob adjusts the parameter on the active screen.
=======
## Menu Navigation and Parameters
<img src="assets\Pasted image 20260609210717.png" width="500">

Navigating the system is entirely handled by the rotary encoder. Pressing the encoder button cycles forward through the available menu screens, while rotating the knob adjusts the parameter on the active screen. 

> > > > > > > 47e29429b24fa01a99daaf1feea373bcf129cf3b

- **Homescreen:** Current time and total water amount per day 
- **Set Water per Day:** Total amount of dispensed water volume per day 
- **Set Hour:** Alters the RTC set-hour
- **Set Minute:** Alters the RTC set-minute 
- **Set Water Hours:** Alters the time when the given water per day is dispensed Note that the daily water amount will be divided by the amount of water times. Example: Water per day 100ml / Watering hours 10/16 = 50ml at 10 am and 50ml at 4 pm 
- **Water per Minute:** The volume of water the pump dispenses in 60s (used for calibration) 

## Calibration

The amount of water the pump dispenses per minute is dependent on the supply voltage and the pump itself. To calibrate the watering system, you must go to the "Water per Minute" screen and press the manual-mode pushbutton. The pump will now run for exactly 60 seconds. After weighing the dispensed water and entering the volume via the rotary encoder, the device is calibrated.

## Powering the Board

<img src="assets\DSCF5536.JPG" width="500">

The board must be powered with 12 V. A USB-PD trigger board is used. The USB-C power supply must be able to deliver 12 V. Note that some power supplies turn off the output because the current draw is too low.
The PD board is glued to the bottom of the housing and connected to the PCB with soldered wires.

## Pump

<img src="assets\img01.JPG" width="500">

The pump must be installed in t e

## Parts

| Part name              | Quantity | Order number | Distibuter |
| ---------------------- | -------- | ------------ | ---------- |
| Pi Pico                | 1        | B09KVB8LVR   | Amazon     |
| Peristaltic Pump       | 1        | B0F99R69CF   | Amazon     |
| USB-C PD Trigger Board | 1        | B0DGXHN5CT   | Amazon     |
| Rotary Encoder         | 1        | B09SG3HF9N   | Amazon     |
| DS3231 + Batteryholder | 1        | B0FN3Z58LH   | Amazon     |
| Push Button            | 1        | B07WPBQXJ9   | Amazon     |
| OLED Display 0,96 inch | 1        | B0CFFK32S8   | Amazon     |

## Uploading the Code

1. upload micropython u2f file
2. Copy lib folder on the pi pico

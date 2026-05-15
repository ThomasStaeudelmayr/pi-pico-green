Automating watering system for microgreens.
this pi pico powered watering system used a peristaltic pump to pump a precice amount of water into the grow area. It has an RTC clock built in and does not use moisture sensors. Moisture sensors are often not reliable, suffer from corrosion etc. 
The oled display and encoder makes it possible to dial in the desired ml of water per day and when the water is dispenced. The ml per despension wil be calculated (water per day / watering times). There is also an dedicated button on the pcb that can be used to manualle dispence water. 
After startup animation. The display shows the current time and the ml per day. When pressing the Encoder the microcontroller will go to the next mune

## Menue
When pressing the rotary encoder you can jump trough the menue. To alter a parameter just jump to the menu point (pressing the encoder button) and dial in the  disired value with the knob. 

- Homescreen 
- Set Water per Day
- Set time 
- Set watering hours
- Set 
- Calibration 

## Calibration 
The ml per seconds is dependent on the pump and the supply voltage.
To calibrate the device. use a scale and a timer 

#### Parts

| Part name              | Quantity | Order number | Distibuter |
| ---------------------- | -------- | ------------ | ---------- |
| Pi Pico                | 1        | RASP PI PICO | Reichelt   |
| Peristaltic Pump       | 1        | B0F99R69CF   | Amazon     |
| USB-C PD Trigger Board | 1        | B0DGXHN5CT   | Amazon     |
|                        |          |              |            |
|                        |          |              |            |
|                        |          |              |            |


  
  

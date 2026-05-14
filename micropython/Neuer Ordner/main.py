from machine import Pin, SoftI2C, RTC
import ds3231
import time
import machine
from rotary import Rotary
from machine import Pin, I2C
from ssd1306 import SSD1306_I2C
import ujson as json
from machine import Pin
import framebuf
import binascii
from neopixel import NeoPixel

# GPIOs
pin_dt = 14
pin_clk = 6
pin_sw = 10
rotary = Rotary(pin_dt, pin_clk, pin_sw)
button = Pin(21, Pin.IN, Pin.PULL_UP)
pumpEnable = Pin(2, mode=Pin.OUT)
neopixelpin = 8

#Variables
waterPerDay = 500
waterPerMinute = 250
menuePointer = 0
newHour = 11
newMinute = 12
value = 0
returnToHomeCounter = 0
returnToHomeLimit = 10
displaySleepCounter = 0
displaySleeplimit = 20
waterHoursIndex = 6
busyFlag = False
buttonEnable = True
timeChangedFlag = False

allWaterHours = ([6],
                 [8],
                 [10],
                 [12],
                 [20],
                 [10,18],
                 [10,12,18],
                 [10,11,15,18],
                 )

pages = (["HOME", 0 ,""],
         ["WATER PER DAY", waterPerDay ," ml"],
         ["SET HOUR", newHour ,""],
         ["SET MINUTE", newMinute ,""],
         ["SET WATER HOURS", allWaterHours[waterHoursIndex] ,""],
         ["WATER PER MINUTE", waterPerMinute ," ml"],)

#HW init
neopixel = NeoPixel(Pin(neopixelpin, Pin.OUT), 1)
pumpEnable.high()
timer = machine.Timer(-1)
rtc = ds3231.RTC()
rtcTime = rtc.ReadTime()
WIDTH =128 
HEIGHT=64
i2c=I2C(0,scl=Pin(13),sda=Pin(12),freq=400000)
oled = SSD1306_I2C(WIDTH,HEIGHT,i2c)
neopixel[0] = (0, 0, 0)
neopixel.write()


def conv(number):
    if(number<10): out = '0'+str(number)
    else: out = str(number)
    return out
    
def loadingAnimation():
    for i in range(8):
        neopixel[0] = (0, i*10, 0)
        neopixel.write()
        filename = 'bitmap/0'+str(8-i)+'.pbm'
        with open(filename, 'rb') as f:
            f.readline() # number
            f.readline() # Creator
            f.readline() # Dimensions
            data = bytearray(f.read())
        fbuf = framebuf.FrameBuffer(data, 128, 64, framebuf.MONO_HLSB)
        oled.invert(0)
        oled.blit(fbuf, 0, 0)
        oled.show()
        time.sleep(0.05)
    time.sleep(1)
    oled.fill(0)
    setPixel(0,0,0)
    
def rotary_changed(change):
    global value
    global menuePointer
    displaySleepCount("reset")
    returnToHomeTimer("reset")
    if change == Rotary.ROT_CW:
        changeValue("increase") 
    elif change == Rotary.ROT_CCW:
        changeValue("decrease") 
    elif change == Rotary.SW_PRESS:
        newPage()
        increaseMenuePointer()
        time.sleep(0.25) 
    elif change == Rotary.SW_RELEASE:
        print('release')
    updateArray()
    if(pages[menuePointer][0] != "HOME"):
        displayPage(pages[menuePointer][0],pages[menuePointer][1],pages[menuePointer][2])
    else:
        displayHomePage()
    
    
        
def displayPage(heading, value, unit):
    oled.fill(0)
    oled.text(heading, 0, 0)
    value = str(value)
    if heading == 'SET WATER HOURS':
        value = ''
        times = len(allWaterHours[waterHoursIndex])
        for x in range(times):
            value = value + str(allWaterHours[waterHoursIndex][x]) + '/'
        value = value[:-1] 
    oled.text(value + unit, 0, 40)
    oled.show()
    

def returnToHomeTimer(action):
    global returnToHomeCounter 
    global returnToHomeLimit
    if action == "reset":
        returnToHomeCounter = 0
    if action == "increment":
        returnToHomeCounter += 1
    if action == "get":
        return returnToHomeCounter
    
def displaySleepCount(action):
    global displaySleeplimit
    global displaySleepCounter
    if action == "reset":
        displaySleepCounter = 0
    if action == "increment":
        displaySleepCounter += 1
    if action == "get":
        return displaySleepCounter
    
def newPage():
    setPixel(1,5,10)
    global newMinute
    global newHour
    global timeChangedFlag
    previousPageHead = pages[menuePointer][0]
    try:
        nextPageHead = pages[menuePointer+1][0]
    except:
        nextPageHead = 0
    enableButton(False)
    if nextPageHead == "SET HOUR":
        rtcTime = rtc.ReadTime()
        newHour = rtcTime[2]
        newMinute = rtcTime[1]
    if previousPageHead == "SET MINUTE":
        rtcTime = rtc.ReadTime()
        if timeChangedFlag == True:
            hour = conv(newHour)
            minute = conv(newMinute)
            second = conv(0)
            week = "0" + '2'
            year = '2020'
            month = '01'
            day = '10'               
            now_time = binascii.unhexlify((second + " " + minute + " " + hour + " " + week + " " + day + " " + month + " " + year).replace(' ',''))
            rtc.SetTime(now_time)
            print('rtc saved')
            timeChangedFlag = False
        else:
            print('rtc not saved')
    if nextPageHead == "HOME":
        enableButton(True)
        storeFlash()
    if nextPageHead == "WATER PER MINUTE":
        enableButton(True)
    if previousPageHead == "WATER PER MINUTE":
        storeFlash()
     
def updateArray():
    global waterPerDay
    global waterPerMinute
    global menuePointer
    global newMinute
    global newHour
    global pages
    global allWaterHours
    pages = (["HOME", 0 ,""],
             ["WATER PER DAY", waterPerDay ," ml"],
             ["SET HOUR", newHour ,""],
             ["SET MINUTE", newMinute ,""],
             ["SET WATER HOURS", allWaterHours[waterHoursIndex] ,""],
             ["WATER PER MINUTE", waterPerMinute ," ml"],
             )
        
def displayHomePage():
    heading = "Home"
    setPixel(0,5,0)
    clock = conv(rtcTime[2]) + ':' + conv(rtcTime[1]) + ':' + conv(rtcTime[0])
    oled.fill(0)
    oled.text(heading, 0, 0)
    oled.text(clock , 0, 20)
    oled.text(str(waterPerDay) + " ml/day", 0, 40)
    oled.show()

def changeValue(action):
    global waterPerDay
    global waterPerMinute
    global menuePointer
    global newMinute
    global newHour
    global waterHoursIndex
    global timeChangedFlag
    if action == 'increase':
        sign = 1
    else:
        sign = -1
    pageHead = pages[menuePointer][0]
    if pageHead == "WATER PER DAY":
        waterPerDay += 10 * sign
        if waterPerDay < 0: waterPerDay = 1000
        elif waterPerDay > 1000: waterPerDay = 0
    if pageHead == "SET WATER HOURS":
        waterHoursIndex += 1 * sign
        if waterHoursIndex < 0: waterHoursIndex = len(allWaterHours)-1
        elif waterHoursIndex > len(allWaterHours)-1: waterHoursIndex = 0
    elif pageHead == "WATER PER MINUTE":
        waterPerMinute += 10 * sign
        if waterPerMinute < 0: waterPerMinute = 250
        elif waterPerMinute > 250: waterPerMinute = 0
    elif pageHead == "SET HOUR":
        newHour += 1 * sign
        if newHour < 0: newHour = 23
        elif newHour > 23: newHour = 0
        timeChangedFlag = True
    elif pageHead == "SET MINUTE":
        newMinute += 1 * sign
        if newMinute < 0: newMinute = 59
        elif newMinute > 59: newMinute = 0
        timeChangedFlag = True
        
def increaseMenuePointer():
    global menuePointer
    menuePointer += 1
    numberOfPages = len(pages)-1
    if menuePointer > numberOfPages:
        menuePointer = 0
        
def handleInterrupt(timer):
    global menuePointer
    if(busyFlag == False):
        global rtcTime
        rtcTime = rtc.ReadTime()
        pageHead = pages[menuePointer][0]
        if pageHead == "HOME":
            if  displaySleepCount("get") >= displaySleeplimit:
                oled.fill(0)
                oled.show()
            else:
                displayHomePage()
                enableButton(True)
                displaySleepCount("increment")
        else:
            returnToHomeTimer('increment')
            if returnToHomeTimer('get') >= returnToHomeLimit:
                returnToHomeTimer('reset')
                displayHomePage()
                enableButton(True)
                storeFlash()
                menuePointer = 0
                print('back to home!')
        checkWaterTime()

def checkWaterTime():
        times = len(allWaterHours[waterHoursIndex])
        rtcTime = rtc.ReadTime()
        HourNow = rtcTime[2]
        MinutenNow = rtcTime[1]
        SecondNow = rtcTime[0]
        for x in range(times):
            timePoint = allWaterHours[waterHoursIndex][x]
            if(timePoint == HourNow and MinutenNow == 0 and SecondNow < 3):
                waterNow()
                break
                       
def enableButton(state):
    global buttonEnable
    buttonEnable = state

     
def waterNow():
    enableButton(False)
    pumpEnable.low()
    global busyFlag
    busyFlag = True
    waterSessionsPerDay = len(allWaterHours[waterHoursIndex]) #Wie oft wird gespritz pro tag
    waterAmountNow = waterPerDay/waterSessionsPerDay #Wie viel Wasser pro Spritzung
    waterDurrationTime = waterAmountNow/waterPerMinute*60 #umrechnung Wasser in Sekunden
    seconds = 0
    neopixel[0] = (50, 10, 10)
    neopixel.write()
    while(seconds < waterDurrationTime):
        oled.fill(0)
        oled.text("WATERING", 0, 0)
        oled.text(str(round(waterDurrationTime - seconds)) + ' s' , 0, 20)
        oled.text(str(round(waterAmountNow)) + " ml" , 0, 40)
        oled.show()
        time.sleep(1)
        seconds += 1
    returnToHomeTimer("reset")
    busyFlag = False
    enableButton(True)
    pumpEnable.high()
    neopixel[0] = (0, 0, 0)
    neopixel.write()
       
def ReadFlash():
    global waterPerDay
    global waterPerMinute
    global waterHoursIndex
    try:
        with open('data.json', 'r') as f:
            data = json.load(f)
            waterPerDay = data["waterPerDay"]
            waterPerMinute = data["waterPerMinute"]
            waterHoursIndex = data["waterHoursIndex"]
    except:
        waterPerDay = 500
        waterPerMinute = 250
        waterHoursIndex = 1
        print("Error reading data.json file")
    print('read'+ str(waterPerMinute))
        
def storeFlash():
    jsonData = {"waterPerDay": waterPerDay,
                "waterPerMinute": waterPerMinute,
                "waterHoursIndex": waterHoursIndex}
    jsonData["waterPerMinute"]=waterPerMinute
    jsonData["waterPerDay"]=waterPerDay
    jsonData["waterHoursIndex"]=waterHoursIndex
    try:
        with open('data.json', 'w') as f:
            json.dump(jsonData, f)
            print("save to file ok!")
            print('store'+ str(waterPerMinute))
    except:
        print("Could not save file!")
        
def button_handler(pin):
    global buttonEnable
    displaySleepCount("reset")
    button.irq(handler=None)
    if buttonEnable == True:
        if pages[menuePointer][0] == "WATER PER MINUTE":
            print('water calibration')
            waterMinuteCalibration()
            buttonEnable = True
            returnToHomeTimer("reset")
        else :
            waterButtonTrigger()
    button.irq(handler=button_handler)
    
def waterMinuteCalibration():
    global busyFlag
    busyFlag = True
    seconds = 0
    pumpEnable.low()
    while(seconds < 59):
        oled.fill(0)
        oled.text("CALIBRATION", 0, 0)
        oled.text(str(round(59 - seconds)) + ' s' , 0, 20)
        oled.show()
        time.sleep(0.1)
        
        seconds += 1
    pumpEnable.high() 
    oled.fill(0)
    oled.show()
    busyFlag = False
    returnToHomeTimer("reset")
    increaseMenuePointer()
    
def waterButtonTrigger():
    y = 0
    pumpEnable.low()
    setPixel(50,10,10)
    while button.value() == False:
        y = y + 0.2
        water = waterPerMinute/60*y
        oled.fill(0)
        oled.text("WATER FLOWS", 0, 0)
        oled.text(str(round(water)) + " ml" , 0, 40)
        oled.show()
        time.sleep(0.2)
    pumpEnable.high()
    setPixel(0,0,0)
    
def setPixel(r,g,b):
    neopixel[0] = (r,g,b)
    neopixel.write()
    
loadingAnimation()
ReadFlash()  
rotary.add_handler(rotary_changed)
displayHomePage()
timer.init(period=1000, mode=machine.Timer.PERIODIC, callback=handleInterrupt)
button.irq(trigger=Pin.IRQ_FALLING, handler=button_handler)

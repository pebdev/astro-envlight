# Astro Envlight

## Presentation

**Goal of the Astro Envlight :**
- Turns on red light when motion (human or not) is detected
- Allow users not to walk blindly in the dark
- Allow users to know when an animal is too close to the equipment :D

**We need this material :**
- (x1) Arduino Nano Type USB-C
- (x3) HC-SR04
- (x1) switch (23 Ø)
- (x1) MOS IRF520
- (x1) 2k2 resistor
- (x1) 120ohm resistor
- (x1) Led strip 12V
- (x1) Buzzer (optional)
- (x1) 3D print (folder meca)


---
## Hardware
### Overview
![](README/overview.png)

Cable connection :
| Type               | Pin  |
|:------------------:|:----:|
| Vin                | Vin  |
| GND                | GND  |
| HC-SR04-01 Trigger |  5   |
| HC-SR04-02 Trigger |  7   |
| HC-SR04-03 Trigger |  3   |
| HC-SR04-01 Echo    |  4   |
| HC-SR04-02 Echo    |  6   |
| HC-SR04-03 Echo    |  2   |
| IRF520 Ctrl        |  A4  |
| Led alive          |  A5  |
| Buzzer             |  8   |

HC-SR04 information :
| Characteristics    | Value        |
|:------------------:|:------------:|
| voltage            | 3.3V - 5V    |
| currnet            | 15mA         |
| frequency          | 40Hz         |
| distances          | 2cm-400cm    |
| angle              | 15 deg       |


Led strip :
- N leds
- consumption    : I = X mA
- input voltage  : Vled = 5V


---
## Arduino IDE

### Settings
**Board** : Arduino Nano

### Packages
Packages to install : 
- NewPing
- CircularBuffer


---
## Arduino Software

### Usage
When you power on the system, if a human, animal, object, etc. move front of the system, leds will be turned on for 5 minutes.

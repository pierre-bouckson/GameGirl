# GameGirl

A homemade handheld game console, built as a **Christmas gift for my nieces**. Everything was made for the occasion: the circuit board, the 3D-printed case (with each girl's name engraved on the front) and the games.

<p align="center">
  <img src="images/front.jpg" alt="A finished GameGirl held in one hand, showing the game menu" width="45%">
  <img src="images/overview.jpg" alt="The four finished GameGirls side by side, switched on" width="45%">
</p>
<p align="center"><em>The finished console: front view, and the four consoles together.</em></p>

<p align="center">
  <img src="images/pcb_front.png" alt="Front of the GameGirl board: screen, joystick and buttons" width="45%">
  <img src="images/pcb_back.png" alt="Back of the GameGirl board: processor, memory, USB-C and battery connector" width="45%">
</p>
<p align="center"><em>The board without its case: front (screen, joystick, buttons) and back (processor, memory, USB-C).</em></p>

## Playing

| Control | In the menu | In a game |
|---|---|---|
| Joystick | choose a game | move |
| **A** | start the game | game action (jump, rotate, speed up...) |
| **START** | - | go back to the menu at any time |

The games: Connect 4, Rocket, 2048, Snake, Pong, Tetris, Flappy Bird, a brick breaker (*Briques*, 20 levels including 4 bosses), Pac-Man (4 mazes), and a hidden one.

The settings screen (**Réglages**; the console's interface is in French) changes the brightness, the volume and the **easy mode**, which simplifies every game for the youngest players. Settings and high scores are kept when the console is turned off.

After 5 minutes without any input, the console goes to sleep: press **A** to wake it up. It charges over USB-C.

### Unlocking Filou, the hidden game

> **Spoiler alert!** The code is **`2165`**.

1. In the menu, open **Réglages**, move down to **CODE PIN** and push the joystick sideways.
2. Up / down changes the digit, left / right changes the position.
3. Confirm with **A**: "FILOU EST DEBLOQUE !" is displayed and *Filou le renard* (Filou the fox) appears in the menu.

Entering the same code again hides Filou. The code can be changed in `firmware/Game/reglages/secret.h` (`SECRET_PIN`).

## Battery

The battery is a 1000 mAh, 3.7 V lithium battery (LiPo 503450).

### Charging

Plug in a USB-C cable. Two lights at the back, near the USB-C port, show the state:

| Light | Meaning |
|---|---|
| Red | charging |
| Green | full |

**Charging stops by itself when the battery is full**, so there is no need to rush to unplug it. If the console stays plugged in, the charger only tops the battery up when it has dropped a little.

- A full charge takes about 2 hours.
- The console charges switched on or off, and can be used while charging.
- While plugged in, the screen shows `USB` instead of the percentage, even when the battery is full: only the green light tells you it is done.

### Battery life

These are estimates calculated from the components, not measurements:

| State | Estimated battery life |
|---|---|
| Playing | about 3.5 to 6 hours (longer with a lower brightness) |
| Asleep | about 1.5 to 4 days |
| Switched off (side switch) | several months |

Sleep is only a pause: the screen is dark, but the memory, the screen electronics and the joystick stay powered. **Use the side switch when you have finished playing.**

At 10 %, the console displays "BATTERIE FAIBLE". When the battery is empty, it displays "BATTERIE VIDE" and goes to sleep. It still uses a little power at that point, so switch it off or charge it the same day.

### Good habits

- Lower the brightness in **Réglages** to play longer.
- Use a USB charger rated 5 V / 1.5 A or more. A computer port may charge more slowly.
- Charge it on a hard surface, at room temperature, with an adult around. Never under a pillow or blanket, in the sun, or below 0 °C: the board does not monitor the battery temperature.
- Getting slightly warm while charging is normal. If it becomes too hot to hold, unplug it.
- Do not leave it plugged in for weeks: staying at 100 % ages the battery.
- Before storing it for a long time, charge it to about 50 %, switch it off with the side switch, and recharge it every 3 months or so.
- If the battery swells, smells or is damaged, stop using and charging it, and take it to a battery recycling point. Do not put it in the bin.
- When replacing it, use a 3.7 V LiPo **with a built-in protection circuit**, of at least 800 mAh, and check the + and - wires against the markings on the board: the plug's polarity is not standardised.

## How it works

- **Processor**: an STM32F429 (ARM Cortex-M4 at 128 MHz), programmed in C with no operating system.
- **Screen**: 2.4 inches, 240 × 320 pixels. The game draws one image in an external memory (SDRAM) while the processor's display controller sends the previous one to the screen on its own, then the two are swapped, so the picture does not flicker.
- **Controls**: an analog joystick, the A, B, START and SELECT buttons, and a buzzer for the sound.
- **Power**: a lithium battery, rechargeable over USB-C. The console warns when the battery is low and goes to sleep before it gets damaged.
- **Saves**: settings, high scores and progress live in a reserved area of the flash memory, which is kept when the games are updated.

| Folder | Contents |
|---|---|
| `firmware/` | the code: `Engine/` (display, sound, battery, saves...) and `Game/` (one folder per game) |
| `PCB/` | the circuit board (KiCad) |
| `boitier/` | the 3D-printed case and its [assembly guide](boitier/README.md) (in French) |

## Installing the firmware

You need `arm-none-eabi-gcc`, `make`, OpenOCD and an ST-LINK probe connected to the SWD header (J3). The console must be switched on and awake.

```sh
cd firmware
make          # build
make flash    # send the program to the console
```

## Resetting the memory

Useful before giving the console away, for example. This command **permanently** erases all high scores, settings and Filou progress, and hides Filou again. The games stay installed.

```sh
openocd -f board/stm32f429disc1.cfg -c "init; reset halt; flash erase_sector 0 11 11; reset run; exit"
```

If old high scores come back, the console once ran an early version of the firmware that stored them elsewhere (2 MB chips only). Run the command again with `flash erase_sector 0 17 23;` added before `reset run`.

# GameGirl

A homemade handheld game console, built as a **Christmas gift for my nieces**. Everything was made for the occasion: the circuit board, the 3D-printed case (with each girl's name engraved on the front) and the games.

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

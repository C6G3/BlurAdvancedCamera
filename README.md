# BlurAdvancedCamera

More views on your car in Blur (2010, PC), and looking around with the mouse. No file of the game is changed.

## The views

In a race, **C** shows the next view:

1. **Interior**: from the driver's eyes
2. **Far**: behind the car, further away
3. **Normal**: the game's own camera
4. **Close**: right behind the car

**The mouse looks around** in every one of them: around the car from outside, out of the windows from inside. When you stop
moving it, the view goes back to the front after two seconds of driving. In a standing car it stays where you turned it.

**Hold C** to move the camera itself:

| while you hold C | outside | in the car |
| --- | --- | --- |
| mouse away from you, towards you | closer, further away | forward, back |
| mouse to the side | | to the side |
| mouse wheel | up, down | up, down |
| right mouse button | everything back | everything back |

What you change is kept, also for the next start. In the car each car has its own place, so every driver can sit right.

The game's own button for the camera (V, or the one on your controller) goes back to the game's own camera. There it changes
between the camera behind the car and the one on the bonnet, as always.

## Install

1. Close Blur and unpack the zip into `[game folder]`, the folder where `Blur.exe` is. If Windows asks whether to replace
   `dinput8.dll`, say yes.
2. Start the game.

That's all. These are there now:

| | |
| --- | --- |
| `[game folder]\dinput8.dll` | the ASI loader, which loads plugins into the game |
| `[game folder]\scripts\BlurAdvancedCamera.asi` | the plugin |
| `[game folder]\scripts\BlurAdvancedCamera.ini` | its settings |

You need version 1.2 of Blur. To take the plugin out again, delete the two files in `[game folder]\scripts`.

## Settings

Open `[game folder]\scripts\BlurAdvancedCamera.ini` with any text editor while the game is closed. Every line is explained in
there: another key instead of C, the views and their order, how fast the mouse turns the view, how far away the cameras are,
how wide you see in the car, and whether the button on your controller steps through the new views, too.

## If something is wrong

Look into `[game folder]\scripts\BlurAdvancedCamera.log`. The plugin writes it anew whenever the game starts.

- **There is no such file:** the plugin wasn't loaded. Take `dinput8.dll` from the zip once more, it belongs next to `Blur.exe`.
  Blur is a 32-bit game; with a 64-bit `dinput8.dll` nothing happens at all.
- **"This is not the Blur.exe the plugin was made for":** the game isn't version 1.2. The plugin stays switched off then.
- **You sit too high, too low or inside the seat:** hold C and move yourself with the mouse and its wheel.

## Thanks

[ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for Ultimate ASI Loader, the `dinput8.dll` in the zip, and
[TsudaKageyu](https://github.com/TsudaKageyu/minhook) for MinHook.

Blur belongs to Activision. This project contains no files of the game. To build the plugin yourself, see
[docs/BUILDING.md](docs/BUILDING.md).

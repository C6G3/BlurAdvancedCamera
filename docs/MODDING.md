# Set the cameras of your car

BlurAdvancedCamera puts the player into the seat of the driver. In each car, the eyes of the driver must be at a different position. When you make an
add-on car, you write this position into a file of the add-on. This guide shows how to find the numbers.

- [Before you start](#before-you-start)
- [Find the position of the eyes](#find-the-position-of-the-eyes)
- [The file BlurAdvancedCamera.ini](#the-file-bluradvancedcameraini)
- [What the 3D model must have](#what-the-3d-model-must-have)
- [Cameras in a script](#cameras-in-a-script)
- [If something is incorrect](#if-something-is-incorrect)

## Before you start

An add-on car is necessary: [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md). The two plugins BlurAdvancedCamera and
[BlurAddOns](https://github.com/C6G3/BlurAddOns) must be in the game.

The cars of the game do not use this file. There, the plugin calculates the position.

## Find the position of the eyes

1. Start a race with your car.
2. Press **C** until you sit in the car.
3. Hold **C** and the right mouse button, and move the mouse. You move forward, back, left and right.
4. Hold **C** and turn the mouse wheel. You move up and down.
5. When the position is correct, go out of the game.
6. Open `[game folder]\scripts\BlurAdvancedCamera.ini`. At its end, find the part with the name of your car:

```ini
[Car 1824408423]
Name=my_car
Interior=0.022 -0.030 -0.034
```

7. Copy the line `Interior=` into the file `BlurAdvancedCamera.ini` of your add-on, below `[Car]`.
8. Delete the part `[Car 1824408423]` from `[game folder]\scripts\BlurAdvancedCamera.ini`. The game then uses the numbers of your add-on.

A click with the mouse wheel, while you hold **C**, sets the camera back to its first position.

## The file BlurAdvancedCamera.ini

This is the full file in an add-on:

```ini
[Car]
Interior=0.022 -0.030 -0.034
Far=1.6 0.15
Close=0.74 0
```

| Line | Function | If the line is not there |
| --- | --- | --- |
| `[Car]` | The lines below it are for the car of this add-on. | The plugin does not read the file. |
| `Interior=` | The position of the eyes, in meters from their usual position: right, up, forward. Use a negative number for left, down or back. | The plugin calculates the position. |
| `Far=` | The far camera. The first number is the distance: 1 is the camera of the game, and 1.6 is farther. The second number is the height in meters. | the settings of the player |
| `Close=` | The near camera, with the same two numbers. | the settings of the player |

**When the player moves a camera, the plugin uses the numbers of the player.** Your numbers are only the start.

## What the 3D model must have

| Part | Why |
| --- | --- |
| a cabin with seats and a dashboard | The player sees it from the seat. |
| `e_SteeringWheel` | The steering wheel turns with the hands of the driver. BlurTriggers does this. |
| `e_door_left`, `e_door_right` | The player gets into the car and out of it at the doors. |

The guide [Parts](https://github.com/C6G3/Blender-Blur-Import-export/blob/main/docs/PARTS.md) tells you how to give a part its name. The position of the
driver is in the table of the car: `DriverOffset` in `my_car.bin`. [26Viewer](https://github.com/C6G3/26Viewer) shows and changes it.

## Cameras in a script

The plugin has no functions for scripts. The game has its own cameras, and a script can use them:

```lua
on_key("F6", function()
    tune["Camera2.CameraChoice"] = "FlyCamera"
    wait(5000)
    tune.reset("Camera2.CameraChoice")
end)
```

| Item | Function |
| --- | --- |
| [`on_key("F6", …)`](https://c6g3.github.io/BlurScriptHook/#on_key) | Runs the lines when you press F6. |
| [`tune["Name"] = value`](https://c6g3.github.io/BlurScriptHook/#tune) | Changes a variable of the game. |
| `Camera2.CameraChoice` | This variable selects the camera. `GameFeed` is the usual camera. |
| `"FlyCamera"` | A camera of the programmers. It stays where it is, and your car drives away from it. |
| [`wait(5000)`](https://c6g3.github.io/BlurScriptHook/#wait) | Waits for 5 seconds. |
| [`tune.reset("Name")`](https://c6g3.github.io/BlurScriptHook/#tune.reset) | Gives the variable its usual value again. |

See [Write scripts](https://github.com/C6G3/BlurScriptHook/blob/main/docs/MODDING.md) and the
[list of variables](https://c6g3.github.io/BlurScriptHook/#variables/Camera2).

## If something is incorrect

| What you see | What you do |
| --- | --- |
| You sit too high or too low, or in the seat. | Do the steps in [Find the position of the eyes](#find-the-position-of-the-eyes) again. |
| The numbers of the add-on have no effect. | Delete the part of this car at the end of `[game folder]\scripts\BlurAdvancedCamera.ini`. |
| The head of the driver is in the picture. | Set `Head=0` in the part `[Interior]` of `[game folder]\scripts\BlurAdvancedCamera.ini`. |

## Related guides

| Guide | Subject |
| --- | --- |
| [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md) | The start for a new car. |
| [Make triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) | Doors and buttons that the player clicks from the seat. |
| [The settings of an add-on](https://github.com/C6G3/BlurAddOns/blob/main/docs/ADD-ON-SETTINGS.md) | Mirrors and lights in the cabin. |

# Set the cameras of your car

BlurAdvancedCamera puts the player into the seat of the driver. In each car, the eyes of the driver must be at a different position. When you make an
add-on car, you write this position into a file of the add-on. This guide shows how to find the numbers.

- [Before you start](#before-you-start)
- [Find the position of the eyes](#find-the-position-of-the-eyes)
- [The file BlurAdvancedCamera.json](#the-file-bluradvancedcamerajson)
- [The normal camera of the game](#the-normal-camera-of-the-game)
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
6. Open `[game folder]\scripts\BlurAdvancedCamera.json`. At its end, in the group `cars`, find the group with the name of your car:

```json
"cars": {
    "1824408423": { "name": "my_car", "interior": { "eyes": [0.022, -0.03, -0.034] } }
}
```

7. Copy `"interior": { "eyes": [0.022, -0.03, -0.034] }` into the file `BlurAdvancedCamera.json` of your add-on. See [the full file](#the-file-bluradvancedcamerajson).
8. Delete the group `"1824408423": { … }` from `[game folder]\scripts\BlurAdvancedCamera.json`. The game then uses the numbers of your add-on.

A click with the mouse wheel, while you hold **C**, sets the camera back to its first position.

## The file BlurAdvancedCamera.json

This is the full file in an add-on:

```json
{
    "interior": { "eyes": [0.022, -0.03, -0.034] },
    "far": { "distance": 1.6, "height": 0.15 },
    "close": { "distance": 0.74, "height": 0 }
}
```

| Item | Function | If it is not there |
| --- | --- | --- |
| `"interior"` / `"eyes"` | The position of the eyes, in meters from their usual position: right, up, forward. Use a negative number for left, down or back. | The plugin calculates the position. |
| `"far"` | The far camera. `distance`: 1 is the camera of the game, and 1.6 is farther. `height`: the number of meters above the camera of the game. | the settings of the player |
| `"close"` | The near camera, with the same two names. | the settings of the player |

The rules for the brackets, commas and quotation marks are the same for all plugins:
[How to write the file](https://github.com/C6G3/BlurAddOns/blob/main/docs/ADD-ON-SETTINGS.md#how-to-write-the-file). If there is an error,
`[game folder]\scripts\BlurAdvancedCamera.log` shows the number of the line.

**When the player moves a camera, the plugin uses the numbers of the player.** Your numbers are only the start.

## The normal camera of the game

The view **normal** is the camera of the game. The plugin does not change it. Its position is in the data of each car: four numbers with the name `AmaxChaseParam` in `<car>.bin`.

| Value | Function | In the cars of the game |
| --- | --- | --- |
| `Distance` | How far the camera is behind the center of the car, in meters. | 4.2 to 6.1, usually 4.65 |
| `Height` | How far the camera is above the center of the car, in meters. The center is at the height of the centers of the wheels. | 1.3 to 3, usually 1.4 |
| `Tilt` | The angle of the camera, in degrees. With a number less than 0, the camera looks down. | -13 to 0, usually -8 |
| `Fov` | How much you see from the bottom to the top of the screen, in degrees. | 65 to 75, usually 65 |

The camera is always in the middle of the car, and it looks straight to the front.

**The far camera and the near camera start from this camera.** They have the same angle, and a multiple of its distance. With a `Distance` of 4.65 and the usual settings, the far camera is
7.4 m behind the center of the car (4.65 × 1.6). The near camera is 3.4 m behind it (4.65 × 0.74). Thus, if you change these four numbers, the three views change together.

| You want to | Do this |
| --- | --- |
| write the numbers | Open `<car>.bin` of your add-on in [26Viewer](https://github.com/C6G3/26Viewer), and click **Edit Mode**. Press **Ctrl + F**, and write `AmaxChaseParam`. |
| see the camera in Blender, and get the numbers from there | [Set the camera behind the car](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/GO-KART.md#15-set-the-camera-behind-the-car) |

If `AmaxChaseParam` is not in your file, the add-on is from an older version of 26Viewer. Make a new add-on with version 0.13 or a newer version, and put your files into it.

## What the 3D model must have

| Part | Why |
| --- | --- |
| a cabin with seats and a dashboard | The player sees it from the seat. |
| `e_SteeringWheel` | The steering wheel turns with the hands of the driver. BlurTriggers does this. |
| `e_door_left`, `e_door_right` | The player gets into the car and out of it at the doors. |

The guide [Parts](https://github.com/C6G3/Blur-Model-Tools/blob/main/docs/PARTS.md) tells you how to give a part its name. The position of the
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
| The numbers of the add-on have no effect. | Delete the group of this car at the end of `[game folder]\scripts\BlurAdvancedCamera.json`. |
| The head of the driver is in the picture. | Write `"head": false` into the group `interior` of `[game folder]\scripts\BlurAdvancedCamera.json`. |

All guides for an add-on car: [Make your own add-on](https://github.com/C6G3/BlurAddOns#make-your-own-add-on).

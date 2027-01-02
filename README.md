# BlurAdvancedCamera

BlurAdvancedCamera is a plugin for Blur (2010, PC). It adds more cameras to the game: the seat of the driver, and a camera that flies. The driver can also
go out of the car, walk, and get into a different car. The plugin does not change the files of the game.

![Four cameras: from the seat, far, normal and close](docs/views.jpg)

## The cameras

Press **C** during a race for the subsequent camera:

| Camera | Where it is |
| --- | --- |
| **Interior** | at the eyes of the driver |
| **Far** | behind the car, farther than in the game |
| **Normal** | the camera of the game |
| **Close** | directly behind the car |

| You do this | Result |
| --- | --- |
| hold the right mouse button, and move the mouse | You look around. When you drive, the camera goes back to the front after two seconds. |
| click with the mouse wheel | The camera looks to the front immediately. |
| hold C and the right mouse button, and move the mouse | You move the camera itself. |
| hold C, and turn the mouse wheel | The camera moves up or down. |
| hold C, and click with the mouse wheel | The camera goes back to its first position. |

The plugin keeps the position for each car.

**V**, or the button on your controller, selects the cameras of the game as before.

In the cabin, the plugin removes the shadow below the car. Without this, the lower half of the cabin is black.

## The camera that flies

![The camera flies from the seat to a position above the track](docs/free%20camera.jpg)

Press **Shift** and **C** at the same time. The camera starts at its position at that time.

| Key | Function |
| --- | --- |
| W, A, S, D | fly forward, left, back, right |
| E, Q | up, down |
| Shift | four times as fast |
| Alt and the mouse wheel | the speed of the camera |
| right mouse button and mouse | look around |
| right mouse button and mouse wheel | zoom |
| H | the display of the game on or off |
| C | back to the car |

The camera goes through walls. While it is in the car, it moves with the car. During this time, the car does not get these keys, but it gets all other keys.

The photo mode of the game also starts at the position of the camera.

## Go out of the car

![The driver next to the car, a car that stops, the driver at a different steering wheel, and a passenger](docs/on%20foot.jpg)

Press **F**. The driver goes out of the car, and the car waits.

| Key | Function |
| --- | --- |
| W, A, S, D | walk |
| Shift | run |
| Ctrl | bend down |
| Space | jump |
| C | the subsequent camera |
| F, next to a car | get in, and drive |
| Alt and F, next to a car | get in as a passenger |
| Tab | go back to the steering wheel of your own car immediately |

You can get into each car that is near you:

1. Stand on the road in front of a car of the computer. The car stops.
2. Press **F** next to it.

> [!CAUTION]
> Do not stand in front of a fast car. The car hits the driver, and the driver falls.

On the map, a small symbol shows your car.

![The map with the symbol of the car](docs/map.jpg)

As a passenger, you use these keys:

| Key | Function |
| --- | --- |
| G | A different driver drives your car for you. Press it again, and this driver goes out. |
| Alt and F | You drive. |
| Shift and F | a different seat |
| F | go out |

## With other players

![A player next to a car, and a player as a passenger](docs/with%20others.jpg)

| Where you play | What occurs |
| --- | --- |
| local network | All players who have this plugin see each other walk, with their names. You can go with them in their cars. When a player is not in their car, you can drive it. The owner can take the car back at all times. Version 0.5 or newer is necessary on all PCs. |
| online | Not possible while plugins are active. See [Online play](#online-play). |

## Install the plugin

Version 1.2 of Blur is necessary.

1. Download the newest `BlurAdvancedCamera-….zip` from the [Releases](https://github.com/C6G3/BlurAdvancedCamera/releases) page.
2. Close Blur.
3. Unzip the file into `[game folder]`. This is the folder that contains `Blur.exe`.
4. If Windows shows a message about `winmm.dll`, replace this file.
5. Start Blur.

To install a newer version, do the same steps. Your settings stay.
Versions before 0.7 used the name `dinput8.dll` for `winmm.dll`. If no other mod uses `dinput8.dll`, delete this file.

> [!NOTE]
> The download of [BlurScriptHook](https://github.com/C6G3/BlurScriptHook) contains this plugin and four other plugins. If you installed it, this
> plugin is in your game.

| File | Function |
| --- | --- |
| `[game folder]\winmm.dll` | Loads plugins into the game. This is the 32-bit version of Ultimate ASI Loader. |
| `[game folder]\scripts\BlurAdvancedCamera.asi` | The plugin. |
| `[game folder]\scripts\BlurAdvancedCamera.json` | Your settings. The plugin makes this file when the game starts for the first time. |

To remove the plugin, delete all files in `[game folder]\scripts` that start with `BlurAdvancedCamera`.

## Settings

Open `[game folder]\scripts\BlurAdvancedCamera.json` with a text editor. The top of the file describes each name. You can change the file while the game runs: save it, and
go back to the game.

| Group | What you can change |
| --- | --- |
| `views` | the key C, the cameras and their sequence, and the button of the controller |
| `interior` | the angle of view, and which parts of the driver you see from his seat. All other cameras show the full driver. |
| `far`, `close` | the distance and the height of these cameras |
| `mouse` | the button and the speed of the mouse |
| `free` | the keys and the speed of the camera that flies |
| `on_foot` | the keys and the speed of the driver on foot, and if cars stop |
| `lan` | what other players see, and if they can drive your car |
| `cars` | The plugin writes this group. Each item in it is a car in which you moved a camera. Delete an item, and the cameras of this car go back to their first position. |

**Example.** The key **X** goes through the views, and the view from the seat shows more:

```json
"views": { "key": "X", "order": ["interior", "far", "normal"] },
"interior": { "field_of_view": 85 },
```

| Item | Function |
| --- | --- |
| `"key": "X"` | The key for the subsequent view. |
| `"order"` | The views and their sequence. The view `"close"` is not in this list, thus you do not get it. |
| `"field_of_view": 85` | How much you see, in degrees. `70` is usual. |
| a name that is not there | The plugin uses its usual value. |

## Make it operate with your own car

| You want to | See |
| --- | --- |
| set the position of the eyes in an add-on car | [Set the cameras of your car](docs/MODDING.md) |
| change the normal camera, and with it the far camera and the near camera | [The normal camera of the game](docs/MODDING.md#the-normal-camera-of-the-game) |
| make an add-on car | [Make an add-on car](https://github.com/C6G3/BlurAddOns/blob/main/docs/MAKE-A-CAR.md) |
| add doors and buttons | [Make triggers](https://github.com/C6G3/BlurTriggers/blob/main/docs/MODDING.md) |
| use the cameras of the game in a script | [Cameras in a script](docs/MODDING.md#cameras-in-a-script) and the [list of variables](https://c6g3.github.io/BlurScriptHook/#variables/Camera2) |

## Online play

You cannot play online while plugins are active. If you select **online** in the multiplayer menu, Blur shows this message:

![The message "ASI loader detected" in the menu of Blur](docs/online.jpg)

To play online:

1. Close Blur.
2. In `[game folder]`, change the name `winmm.dll` to `winmm.dll.bak`. All plugins are then off.
3. Start Blur.

To use the plugins again, close Blur, and remove `.bak` from the name. Single player, split-screen and the local network are always possible.

## If something is incorrect

First, open `[game folder]\scripts\BlurAdvancedCamera.log`. The plugin writes this file again each time the game starts.

| What you see | Cause | What you do |
| --- | --- | --- |
| There is no log file. | The game did not load the plugin. | Put `winmm.dll` from the zip file next to `Blur.exe` again. Blur is a 32-bit program. A 64-bit `winmm.dll` does not work. |
| "This is not the Blur.exe the plugin was made for" | Your game does not have version 1.2. | Install version 1.2 of Blur. |
| You sit too high or too low, or in the seat. | The position of the eyes is not correct for this car. | Hold C, and move the camera with the right mouse button and the mouse wheel. |
| In a different car, the display of the game shows the speed of your own car. | The game shows only your own car. | This is correct. |

If this does not help you, [write to us](https://github.com/C6G3/BlurAdvancedCamera/issues), and add the log file.

## Thanks

- [ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) made Ultimate ASI Loader, the `winmm.dll` in the zip file
  ([license](third_party/ultimate-asi-loader/LICENSE.txt)).
- [TsudaKageyu](https://github.com/TsudaKageyu/minhook) made MinHook ([license](third_party/minhook/LICENSE.txt)).

Blur is the property of Activision. This project contains no files of the game. To build the plugin, see [docs/BUILDING.md](docs/BUILDING.md).

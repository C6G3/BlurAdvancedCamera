# Build BlurAdvancedCamera

This guide is for developers. A player does not build the plugin: the [Releases](https://github.com/C6G3/BlurAdvancedCamera/releases) contain all files.

`[game folder]` is the folder that contains `Blur.exe`.

## Build and install

Visual Studio 2022 with **Desktop development with C++** is necessary.

1. Open PowerShell in the folder of the project.
2. Build the plugin:

   ```powershell
   .\build.ps1 -Test
   ```

   The plugin and the ASI loader are then in the folder `dist`. With `-Test`, a program also examines the cameras without the game.
3. Close the game.
4. Put the files into the game:

   ```powershell
   .\install.ps1 -Game "[game folder]"
   ```

To remove the plugin, close the game, and use this command:

```powershell
.\install.ps1 -Game "[game folder]" -Remove
```

The game is a 32-bit program. Thus all files must be 32-bit. If a file is not 32-bit, the build stops with an error.

## How the plugin operates

For each picture, the game moves its cameras and selects one of them. Immediately after that, the plugin puts its own camera in the position of the
selected camera. All other functions of the game then use this camera: vibration, blur, sound and scenes.

### The cameras

- **Far** and **close** are the camera of the game behind the car, at a different distance. They follow the car as smoothly as the camera of the game.
  When you look around, the camera moves around the car. The ray test of the game keeps the camera out of walls.
- **Interior** is at the head of the driver. The data of each car contains the position of the driver (`DriverOffset`), the steering wheel, and the side on
  which the driver sits. In this camera, you cannot see the head of the driver: the plugin moves all points of the head to one point in the collar. The
  settings can also hide the arms and the body.
- **The free camera** also uses the position of the selected camera. In the car, its position is relative to the car. Out of the car, its position is
  relative to the world.
- **The photo mode** of the game has its own camera. This camera always starts behind the car, and it has limits. The plugin starts it at the position of
  the last picture. If you come from **Interior** or from the free camera, the plugin moves the camera, and there are no limits.

The ini file contains the positions of the cameras. The first section is for all cars. A car whose camera you moved has its own section,
`[Car <number>]`. BlurAddOns can add lines that start with `AddOn` for a new car. The plugin uses the
lines of the player first.

### The display of the race

- **The power-ups** have two positions in the game: on the rear of the car, and on the screen. The game uses the second position for its camera on the hood.
  The plugin selects this position for **Interior** and **Close**.
- **The HUD** has a switch in the game, `UI.Render`. This switch hides all menus. Thus the plugin uses it only during a race.
- **The panel with the keys** is a drawing in memory. The plugin puts it on the finished picture with the Direct3D 9 device of the game.
- **The symbol of the car on the map** is also a drawing. When the game shows its map, the plugin calculates the position of the car from the numbers of
  the map. It also turns the arrow of the player to the direction in which the player looks.

### The driver on foot

`src/Walker` calculates the movement of the player. A small number of rays for each picture find the ground, walls and cars. This occurs after the
cars move, and before the game moves its drivers and cameras. Thus the body and the camera agree in each picture.

The body is the model of the driver from the car. The plugin puts it at the correct position for each picture. `src/Body` calculates its posture for
each movement, for example when the driver walks, jumps, falls or sits. A posture contains the angle of each bone. `mix()` changes one posture smoothly
into a different one. To add a new movement, write one more function in this file.

The game moves a driver only near the camera, and hides the driver of a transparent car. `src/Figures` prevents these two effects.

A person on a different seat gets the posture of the driver of that car, as in a mirror, with the hands on the legs. If a different person drives the car
of the player, the plugin uses the model of a driver who is far away.

### Other cars

The game sends a message with throttle, brake and steering to each car. When you drive a car of the computer, the plugin writes your keys into this
message. At the same time, it tells your own car that the handbrake is on. When you are in front of a car of the computer, the plugin tells this car to
brake.

The game puts a car that does not move back on the track. The plugin prevents this for cars that wait. The displays continue to show the data of your own
car.

The game had a fault: it stopped when the camera followed a car that was not the car of the player. The cause was the player number -1. The plugin
uses the first player as a replacement.

### Other players in a local network

The plugins tell each other where their players are. They use the network connection of the game. `src/Talk` sends the messages: 15 times each second
for a player on foot, and less frequently for all other players. `src/Others` keeps the messages of the other players, and makes smooth movements from
them.

The game ignores these messages. Thus it is not necessary that all players have the plugin.

A car always moves on the PC of its owner. A player who drives this car sends throttle, brake and steering to that PC. The PC of the owner also decides
who can drive the car.

Online, all these functions are off. See `kTripsOnline` in `src/Game.cpp`.

## Find a problem

1. In `[game folder]\scripts\BlurAdvancedCamera.json`, add `"trace": true` to the group `views`.
2. Start the game and a race.
3. Read `[game folder]\scripts\BlurAdvancedCamera.log`.

The plugin writes the positions of all items into this file one time each second.

## The folders of the project

| Folder or file | Contents |
| --- | --- |
| `src/Views`, `src/FreeCamera` | the cameras |
| `src/Walker`, `src/Body` | the movement of a person on foot, and the posture of the body |
| `src/Trip` | the car and the seat of the player, and what the cars must do |
| `src/Others`, `src/Talk` | the other players of a race, and the messages between the PCs |
| `src/Figures` | the positions of all drivers, and the parts of a driver that you cannot see |
| `src/Game` | the connection between all these files and the game |
| `src/Input`, `src/Keys` | the mouse and the keys |
| `src/Hint`, `src/Mark`, `src/Letters`, `src/Canvas` | the panel with the keys, the symbol on the map, and the names of the players |
| `src/Painter` | puts these drawings on the picture |
| `src/Settings` | the `BlurAdvancedCamera.json` of the player, and of an add-on car |
| `src/SettingsTree.hpp` | reads `.json` files, and tells the user which line has an error. This file is the same in all five plugins. If you change it, copy it into the others. |
| `src/AddOn` | gets the file of an add-on car from BlurAddOns |
| `src/game` | the addresses in `Blur.exe`, and the structure of cameras and of the map in memory |
| `src/OnlineLock.hpp` | the message that prevents online play |
| `src/Plugin` | the start of the plugin |
| `src/BlurAdvancedCamera.json` | the settings. The build puts them into the plugin. The plugin makes the file when the game starts for the first time. |
| `tests` | `views_test` examines the cameras, the driver on foot and the settings |
| `tools` | `make_game_bytes.py` writes down the first bytes of each function that the plugin uses. `get_loader.ps1` gets the ASI loader. |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the license of the ASI loader |

`src/Views`, `src/FreeCamera`, `src/Walker` and `src/Body` do not use the game directly. Thus the tests can use them without the game.

## Make a release

1. Write the new version into `CMakeLists.txt`.
2. Write the changes into `docs/releases/v<version>.md`. GitHub shows this text on the page of the release.
3. Commit the files, and push them to `main`.
4. Push a tag with the name of the version, for example `v0.8.0`.

`.github/workflows/release.yml` then makes the `.zip` file and the release.

## The ASI loader

The ASI loader is not in this repository. `tools/get_loader.ps1` gets the 32-bit version from an official release of
[Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), and compares its checksum. Then it changes the name from `dinput8.dll` to
`winmm.dll`. Other mods for Blur use the name `dinput8.dll`, and AMAX uses the name `d3d9.dll`.

# Building BlurAdvancedCamera

You need Visual Studio 2022 with "Desktop development with C++". In PowerShell, in the folder of the project:

```
.\build.ps1                                 builds the plugin and gets the ASI loader, both into the folder dist
.\build.ps1 -Test                           also tries the views outside the game
.\install.ps1 -Game "[game folder]"         puts them into the game (close it first)
.\install.ps1 -Game "[game folder]" -Remove takes the plugin out again
```

Everything has to be 32-bit, like the game; the build refuses anything else.

GitHub builds every push in the same way. A tag such as `v0.1.0` makes a release out of it, with the text from `docs/releases`.

## How it works

Once per picture the game moves its cameras and chooses one of them. Right after that, the plugin puts its own picture in
that camera's place. Everything the game does with a camera afterwards works on: shaking, blur, the sound, its own scenes.

- **Far** and **close** are the game's camera behind the car, brought further away or closer. So they follow the car as softly
  as the game's own. Looking around carries the camera around the car as a whole; the game's own ray test keeps it out of
  walls.
- **Interior** sits where the car's data puts the driver's head: the place of his figure (`DriverOffset`), the steering wheel,
  and which side he sits on. The makers of Blur had planned such a camera; its numbers are still in the data of every car.
  His head is gone meanwhile: when the game has worked out how his skin is moved, all of the head goes to one point in his
  collar. In the same way the settings can leave out his arms and his body.
- **The power-ups** exist twice in the game's own display: on the car's tail, and flat on the screen for its camera on the
  bonnet. In the car and close up the plugin asks for the second one.
- **The places of the cameras** are in the ini: once for all cars, and in a section `[Car <number>]` for each car in which the
  player has moved one. BlurAddOns can write lines called `AddOn...` there for a car that brings its own; the player's lines
  come first.

With `Trace=1` under `[Views]` in the ini, the plugin writes once a second into its log where everything is.

## What is where

| | |
| --- | --- |
| `src/Views` | the views and looking around. Knows nothing about the game, so `tests` can try it |
| `src/Game` | reads the cameras and the car out of the running game, and puts the picture back |
| `src/Input`, `src/Keys` | the mouse and the key, out of the messages that Windows sends to the game's window |
| `src/Settings` | the ini |
| `src/game` | the places in `Blur.exe` the plugin uses, and what the game's cameras look like in memory |
| `src/Plugin` | the start, and the functions of the game it steps into |
| `src/BlurAdvancedCamera.ini` | the settings as they are at first. They are inside the plugin, which writes them down when there are none |
| `tools` | `make_game_bytes.py` notes the first bytes of every function used; `get_loader.ps1` gets the ASI loader |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the licence of the ASI loader |

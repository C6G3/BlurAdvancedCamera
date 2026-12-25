# Building BlurAdvancedCamera

You need Visual Studio 2022 with "Desktop development with C++". In PowerShell, in the folder of the project:

```
.\build.ps1                                 builds the plugin and gets the ASI loader, both into the folder dist
.\build.ps1 -Test                           also tries the views outside the game
.\install.ps1 -Game "[game folder]"         puts them into the game (close it first)
.\install.ps1 -Game "[game folder]" -Remove takes the plugin out again
```

Everything has to be 32-bit, like the game; the build refuses anything else.

## How it works

Once per picture the game moves its cameras and chooses one of them. Right after that, the plugin puts its own picture in
that camera's place. Everything the game does with a camera afterwards works on: shaking, blur, the sound, its own scenes.

- **Far** and **close** are the game's camera behind the car, brought further away or closer. So they follow the car as softly
  as the game's own. Looking around carries the camera around the car as a whole; the game's own ray test keeps it out of
  walls.
- **Interior** sits where the car's data puts the driver's head: the place of his figure (`DriverOffset`), the steering wheel,
  and which side he sits on. The makers of Blur had planned such a camera; its numbers are still in the data of every car.

## What is where

| | |
| --- | --- |
| `src/Views` | the views and looking around. Knows nothing about the game, so `tests` can try it |
| `src/Game` | reads the cameras and the car out of the running game, listens to the key and the mouse |
| `src/game` | the places in `Blur.exe` the plugin uses, and what the game's cameras look like in memory |
| `src/Plugin` | the start, and the three functions of the game it steps into |
| `scripts` | the settings that come with the plugin |
| `tools` | `make_game_bytes.py` notes the first bytes of every function used; `get_loader.ps1` gets the ASI loader |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the licence of the ASI loader |

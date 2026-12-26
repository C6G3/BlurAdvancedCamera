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
- **The free camera** puts its picture in the same place. In the car it is counted from the car, outside from the world. The keys come
  out of the messages of Windows; from what the game reads from the keyboard they are taken out meanwhile. The HUD is switched with a
  switch of the makers, `UI.Render`, and only while the race's own screen is open, because it hides every menu, too.
- **The panel with the keys** is drawn in memory and laid over the finished picture, with the game's own Direct3D 9.
- **The photo mode** has a flying camera of its own, which the game always puts behind the car and keeps out of walls, within a circle
  and below a height. The plugin puts it where the last picture was taken from. When that was in the car, or the free camera, it also
  does its steps, and then none of these limits count.
- **On foot** the player moves by himself: a few rays per picture feel for the ground, for walls and for cars, the rest is worked out in
  `src/Walker`. That happens after the cars have moved and before the game moves its drivers and cameras, so that his body and the camera
  belong to the same moment; otherwise he trembles while he runs.
- **His body** is the figure of his driver. For every picture it is put where he stands, and its skin gets a posture out of `src/Body`,
  which works out how he walks, runs, crouches, jumps, falls and sits. A posture says how each bone is turned; so any other movement is
  just one more function there, and `mix()` leads from one to the other. The game moves a driver only near the camera, and takes him out
  of the picture while his car is see-through; `src/Figures` undoes both.
- **Whoever sits on another seat** gets the posture of the driver of that car, mirrored and with the hands on his legs. Somebody at the
  wheel of the player's car is the driver of another one, far away, with the posture that the player's own figure would have there.
- **Other cars:** the game tells every car its throttle, brake and steering in a message. Whoever drives one of the computer's cars gets
  his own keys into that message, and his own car hears meanwhile that its handbrake is on. In the same way a computer's car hears that
  it has to brake, when somebody on foot is in its way. The game puts a car that stands still back on the track, already rolling, so it
  isn't asked about those that wait. The displays stay those of the player's own car.
- **The mark on the map** is laid over the finished picture as well. Whenever the game draws its round map, the plugin works out with the
  numbers of that map where on the screen the player's car belongs. The arrow in the middle is the game's own: it stands for the player and
  points where his car does, so the plugin turns it farther, to where he looks or where the car goes that he sits in.
- **The places of the cameras** are in the ini: once for all cars, and in a section `[Car <number>]` for each car in which the
  player has moved one. BlurAddOns can write lines called `AddOn...` there for a car that brings its own; the player's lines
  come first.

With `Trace=1` under `[Views]` in the ini, the plugin writes once a second into its log where everything is.

## What is where

| | |
| --- | --- |
| `src/Views`, `src/FreeCamera` | the views and looking around, and the camera that flies |
| `src/Walker`, `src/Body` | somebody on foot, and how his body moves. All four know nothing about the game, so `tests` can try them |
| `src/Trip` | in which car and on which seat the player is, or outside; what the cars hear meanwhile |
| `src/Figures` | who sits or stands where, other than the game has it, and what of a figure isn't shown |
| `src/Game` | reads the cameras and the car out of the running game, and puts the picture back |
| `src/Input`, `src/Keys` | the mouse and the keys, out of the messages that Windows sends to the game's window |
| `src/Hint`, `src/Mark` | the panel with the keys, and the mark of the car on the map: drawn in memory, with `src/Canvas` |
| `src/Painter` | how both get onto the picture |
| `src/Settings` | the ini |
| `src/game` | the places in `Blur.exe` the plugin uses, and what the game's cameras and its map look like in memory |
| `src/Plugin` | the start, and the functions of the game it steps into |
| `src/BlurAdvancedCamera.ini` | the settings as they are at first. They are inside the plugin, which writes them down when there are none. The licences are in there as well |
| `tools` | `make_game_bytes.py` notes the first bytes of every function used; `get_loader.ps1` gets the ASI loader |
| `third_party` | [MinHook](https://github.com/TsudaKageyu/minhook), and the licence of the ASI loader |

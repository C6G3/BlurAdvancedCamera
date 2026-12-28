# BlurAdvancedCamera

More views on your car in Blur (2010, PC), looking around with the mouse, a camera that flies, and a driver who gets out, walks, and
gets into any other car: also into those of the other players.
No file of the game is changed.

![From the driver's seat, around the car at speed, the game's own view, and close up](docs/views.jpg)

## The views

In a race, **C** shows the next view:

1. **Interior**: from the driver's eyes
2. **Far**: behind the car, further away
3. **Normal**: the game's own camera
4. **Close**: right behind the car

**Hold the right mouse button and move the mouse** to look around, in every one of them: around the car from outside, out of the
windows from inside. Two seconds after you have let go, the view goes back to the front while you drive. In a standing car it
stays where you turned it. **A click with the mouse wheel** looks ahead again at once.

**Hold C** as well, and you move the camera itself:

| while you hold C | outside | in the car |
| --- | --- | --- |
| right mouse button, mouse away from you or towards you | closer, further away | forward, back |
| right mouse button, mouse to the side | | to the side |
| mouse wheel | up, down | up, down |
| click with the mouse wheel | everything back | everything back |

What you change is kept for this car, also for the next start. All other cars stay as they are, so you can find the right
place in each of them once.

**The cabin isn't black any more.** The game lays the shadow below a car over the lower half of its cabin, too. While you sit in there, it
is left out, and you see the steering wheel and everything below it. `Shadow=1` in the settings brings it back.

In the car, your power-ups are at the bottom left. Looking back (Tab) shows what is behind the car, as always. Of the driver
you see his arms and his body; his head is left out, because that is where you sit. In the settings you can choose what is
shown of him.

The game's own button for the camera (V, or the one on your controller) goes back to the game's own camera. There it changes
between the camera behind the car and the one on the bonnet, as always.

## The free camera

![It begins where you sit, and flies anywhere](docs/free%20camera.jpg)

**Shift and C** together, and the camera flies, from the place you are looking from at that moment:

| | |
| --- | --- |
| W, A, S, D | fly |
| E, Q | up, down |
| Shift | four times as fast |
| Alt and the mouse wheel | how fast it flies |
| right mouse button and the mouse | look around |
| right mouse button and the wheel | zoom. A click with the wheel undoes it |
| H | HUD off, on |
| C | back to the car |

The keys also stand on the screen for some seconds when it begins, but never while the HUD is off: so a picture has nothing on it
but the game.

Nothing is in its way, not even a wall. If it begins in the car, it goes along with the car, and you can look at everything in there;
as soon as you fly out, it stays in the world and lets the car drive on. Your car doesn't get these keys meanwhile, but it still gets
all the others, and those of a controller.

**The photo mode** of the game, in its pause menu, begins where you are looking from as well: also from the driver's seat, and from
anywhere the free camera has flown. There, too, the right mouse button looks around and the wheel zooms.

## Getting out

![Beside the car, a computer's car that stops, at its wheel, and a driver for your own](docs/on%20foot.jpg)

**F** gets you out of your car, and you stand beside it on your own feet, with the body of your driver. Your car waits with its
handbrake on. The camera stays as near as it was: from the driver's seat you go on seeing with your own eyes, and from far behind the
car it is far behind you.

| | |
| --- | --- |
| W, A, S, D | walk |
| Shift | sprint |
| Ctrl | crouch |
| Space | jump |
| right mouse button and the mouse | look around |
| C | the camera: from your eyes, far, close. In the same order as in the car |
| F beside a car | get in and drive |
| Alt and F beside a car | get in as a passenger |
| Tab | back to the wheel of your own car at once, from anywhere |

**You can get into every car close by**, not only into your own. In one of the computer's you take the wheel, and its driver moves over to
the other seat. They race on, of course, so **stand in the way of one, and it stops for you**; it waits as long as you are beside it. Step out
in time, though: at full speed a car needs a long way to stop, and whoever gets hit is on the ground for a moment. So is whoever jumps out
at full speed.

**Where is my car?** While you aren't in it, the round map shows it as a small tile with a car, at the edge when it is far away.
The arrow in the middle is you, and while you walk the map shows less of the world, so that you see how close you are.

![On the way back to the car, and the same map large](docs/map.jpg)

**As a passenger** you sit on the other seat in front:

| | |
| --- | --- |
| G | in your own car: another driver of the race comes and drives it. Once more, and your car stops and is yours alone |
| Alt and F | take the wheel, also on the way |
| Shift and F | another seat |
| F | get out |
| Tab | in another car: back to the wheel of your own |

A driver whom you have called races for you: his place, his fans and his power-ups count as yours. Without one, your car just stands there,
and you can take a break.

What you can do stands on the screen.

## With other players

![A player beside his car, and riding along with him](docs/with%20others.jpg)

In a race over your local network, everybody who has this plugin sees the others get out, walk and get in. Whoever walks has his name over
his head.

**Their cars are open to you, too:**

| | |
| --- | --- |
| the player sits in it | ride along with him: Alt and F beside his car, and Shift and F for another seat |
| the player has got out, or sits in another car | you can drive it, too: F beside his car |

**Your car stays yours.** Take the wheel again, with F beside it or with Tab from anywhere, and you have it back at once; whoever drove
it sits beside you then. If you would rather keep it for yourself, lend nobody your car in the settings. There you can also switch the names
off, or all of this.

Every player needs version 0.5 or newer for that, and nothing has to be set up. Whoever doesn't have the plugin races on as always, and sees
your car stand there while you are out of it. With [BlurTriggers](https://github.com/C6G3/BlurTriggers) 0.3 or newer, everybody also sees the
doors that one of you opens.

Good to know: while you drive another car, the display of the race still shows the speed and the place of your own. All of this is
tried with two players on a local network. If you play with more, please
[say how it went](https://github.com/C6G3/BlurAdvancedCamera/issues).

**Online you stay in your car.** The views, looking around and the free camera work there, but nobody gets out, drives another car or has a
computer driver. The servers belong to others, who are strict about cheating, and nobody shall lose his account over this.

## Install

1. Close Blur and unpack the zip into `[game folder]`, the folder where `Blur.exe` is. If Windows asks whether to replace
   `dinput8.dll`, say yes.
2. Start the game.

That's all. These are there now:

| | |
| --- | --- |
| `[game folder]\dinput8.dll` | the ASI loader, which loads plugins into the game |
| `[game folder]\scripts\BlurAdvancedCamera.asi` | the plugin |
| `[game folder]\scripts\BlurAdvancedCamera.ini` | your settings. The plugin writes this file when the game starts for the first time |

An update goes the same way, and your settings stay; the plugin only adds what is new.

You need version 1.2 of Blur. To take the plugin out again, delete everything called `BlurAdvancedCamera` in
`[game folder]\scripts`.

## Settings

Open `[game folder]\scripts\BlurAdvancedCamera.ini` with any text editor. Every line is explained in there: another key instead of
C, the views and their order, which button of the mouse looks around and how fast, how far away the cameras are, how wide you
see in the car, what you see of the driver, the keys for flying and for walking, whether cars stop for you, whether the map shows your
car, what other players see and may do, and whether the button on your controller steps through the new views, too. You can do that while the game runs: save the file, go back into the game, and it is done.

At its end the plugin writes the cars in which you have moved a camera, each with its name. Delete such a part, and the
cameras of this car are back where they were. Delete the whole file, and at the next start everything is as it was at first.

## If something is wrong

Look into `[game folder]\scripts\BlurAdvancedCamera.log`. The plugin writes it anew whenever the game starts.

- **There is no such file:** the plugin wasn't loaded. Take `dinput8.dll` from the zip once more, it belongs next to `Blur.exe`.
  Blur is a 32-bit game; with a 64-bit `dinput8.dll` nothing happens at all.
- **"This is not the Blur.exe the plugin was made for":** the game isn't version 1.2. The plugin stays switched off then.
- **You sit too high, too low or inside the seat:** hold C and move yourself, with the right mouse button and with the wheel.
- **Something else?** [Write it down here](https://github.com/C6G3/BlurAdvancedCamera/issues), with the log.

## Thanks

[ThirteenAG](https://github.com/ThirteenAG/Ultimate-ASI-Loader) for Ultimate ASI Loader, the `dinput8.dll` in the zip
([licence](third_party/ultimate-asi-loader/LICENSE.txt)), and [TsudaKageyu](https://github.com/TsudaKageyu/minhook) for MinHook
([licence](third_party/minhook/LICENSE.txt)).

Blur belongs to Activision. This project contains no files of the game. To build the plugin yourself, see
[docs/BUILDING.md](docs/BUILDING.md).

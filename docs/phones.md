# Phones

The client in a browser ([The client in a browser](web.md)) plays by touch too, as on a phone. A
stick walks, taps pick and walk, an attack button has the skills round it, a finger or two turn and
zoom the camera, and the windows take a finger. The same C++ draws the game on a computer and on a
phone, and a few places ask `TouchScreen()` which one it's on.

## Telling a phone

`TouchScreen()`, in `client/device.h`, is false for the client on a computer. In a page, `?touch=1`
in the address turns the touch controls on and `?touch=0` turns them off. Without either, they're
on for a screen whose pointer is a finger, as CSS's `(pointer: coarse)` says, and from the first
time a finger touches the screen, as on a laptop with a touchscreen. There's no setting for it yet.

## Fingers

| Touch | Does |
|---|---|
| The stick, in the bottom left | Walks, and pushed far, runs |
| A tap on the ground, or a place on the map | Walks there, round what's in the way |
| A tap on a monster or an enemy | Picks it |
| A tap on someone | Talks, teaches or gives a quest |
| A tap on the target's frame | Lets go of what's picked |
| The big button, in the bottom right | Swings what you hold, running up to what's picked first |
| The buttons round it | The skills, a page at a time, with the last one turning the page |
| A finger dragged across the world | Turns the camera round and up |
| Two fingers pinched | Zoom in and out |
| The bag's button, and the menu's | The bag, and the menu, which lists the windows |
| A tap on an item, twice | Uses it, or wears it |
| An item held for half a second | Its menu, where Split moves half a stack |

A page tells the GUI of its first finger alone, as the mouse, and raylib calls a second finger the
right button, which is why the client keeps track of each finger (`Fingers`, in `client/touch.h`),
by its id, from raylib's touch points. A finger belongs to what it landed on, a window, one of the
touch controls, the stick's zone or the world, in that order, and keeps it until it lifts. A thumb
that walks off the stick into the world keeps walking, and a thumb on the stick and another finger
on a skill both act.

- A finger the world owns that lifts within 0.3 s, within 12 points of where it landed, is a tap,
  and one that's gone further is a drag, which turns the camera at 0.005 radians a point, as the
  right button's drag does on a computer. Two of them pinch, and the camera comes as much closer
  as they spread.
- The stick floats. Its base is where the thumb landed, in the left 40% of the screen below its top
  quarter, and its knob follows the thumb up to 56 points out. Within 12% of that it stands
  still, and past it, it walks the knob's way at full length, at whatever angle, and runs past 75%.
  A half-pushed stick could walk at half speed, as the server takes a length up to one, but the
  animator's gaits and the client's prediction have the keys' two speeds.
- The touch controls are in the screen's own points, CSS pixels in a page. A skill's disc is 52
  across and the attack button 72, past the 44 Apple's guidelines ask for, whatever the interface's
  scale.
- The GUI still has the first finger as its mouse, which keeps windows, sliders and the bag's drags
  working. Before rlImGui hands it over, the client tells ImGui its mouse is a touch screen, which
  has no hover before a press, with a drag that starts 12 points out and a double tap that can land
  24 from the first. A finger held still on a window for half a second is a right click, and once a
  finger has lifted, the mouse goes off the screen, so a tooltip doesn't stay up.

## On a phone's screen

The HUD keeps a computer's places for now, which are wider than a phone held on its side at the
interface's smallest scale, 0.75. On a touch screen the bag's and the menu's buttons sit along the
bottom, in the middle, as the bottom right is the attack button's. The chat starts closed, as a
button in the bottom left, which leaves the rest of that corner to the stick, and the quests and the
round trip, which a computer shows under the minimap, stay off the skills' arcs there.

A canvas brings up no keyboard, and a phone can't type into the login or the chat yet. Without
`?gateway=` in its address the page plays offline, which needs no login, and fingers play that
world as they would the servers'.

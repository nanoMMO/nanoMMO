# 57. Phones play the browser's client with a floating stick, taps and an attack button

## Status

Accepted

## Context

The client runs in a browser
([0029](0029-the-client-in-a-browser-with-emscripten.md)), and reaches the servers from one through
the gateway ([0032](0032-the-browser-reaches-the-servers-through-a-gateway.md)), and a phone's
browser could open it. On a phone a tap pressed the GUI's buttons, as a page makes its first finger
the left button, and the bag's drags worked, but the game took its walking, its camera and its
skills from keys, a right-button drag and a wheel, which a phone hasn't got. A second finger came to
raylib as the right button, and a lifted finger left the GUI hovering where it was.

Episode 110 gave the browser's client touch controls, and the phone apps that come after it, an
Android build and an iPhone app around this page, take the same controls.

## Decision

- **Our own fingers.** `Fingers` (`client/platform/touch.h`) keeps each finger by its id, from raylib's
  touch points, and each belongs to what it landed on, a window, a touch control, the stick's zone
  or the world, until it lifts. A tap is 0.3 s and 12 points, past which a finger drags, and a long
  press is half a second still.
- **A floating stick, and a tap to walk there.** The stick's base is where the thumb landed, in the
  left 40% of the screen below its top quarter, and it walks at full length at whatever angle past
  12% of its 56 points, and runs past 75%, through `Movement()` and `Running()`, as the keys do. A
  tap on the ground walks there by A*, through the double click's `walk_to`, and keeps what's
  picked.
- **The camera.** A finger dragged across the world turns and tilts it as the right button does,
  and two pinch it in and out.
- **An attack button with the skills round it.** The swing is a disc 72 points across in the
  bottom right, and the other skills sit round it on two arcs of discs 52 across, seven at a time,
  with a button for the next page. The touch controls are in the screen's own points, whatever the
  interface's scale.
- **Windows.** The GUI keeps the first finger as its mouse, as a touch screen, with a long press for
  the right button and the mouse taken off the screen after a lift. A phone has the bag's and the
  menu's round buttons, and the menu lists the windows. The bag's menu has Split, and crafting has a
  round button, on a computer too.
- **Telling a phone.** `?touch=1` or `?touch=0` in the address, and otherwise a coarse pointer, or a
  first touch. There's no setting yet.

## Alternatives considered

- The stick alone, or taps alone. The stick steps out of a monster's telegraph
  ([0035](0035-a-monsters-skill-lands-where-it-was-aimed.md)) as the keys do, and a tap goes far,
  round what's in the way, so both stay.
- An analog stick, walking slower as it's pushed less. The server takes a length up to one, but the
  animator's gaits and the prediction have the keys' two speeds, and it waits for them.
- A tap on the ground letting go of what's picked, as a click does on a computer. On a phone a tap
  is how you walk, and losing the pick would cost a second tap on the monster.
- The hotbar along the bottom, as on a computer. Its fourteen slots don't fit a phone's width at
  the smallest scale, and the bottom corners are the thumbs'.
- raylib's own gestures, and its touch points read straight. Its page calls the second finger the
  right button and its gestures follow one finger, so a thumb on the stick and a tap on a skill
  couldn't both act.

## Consequences

- The client takes fingers in a phone's browser, and an Android or iPhone app that shows the same
  client takes the same controls.
- The rest of the HUD keeps a computer's places, which are wider than a phone at the interface's
  smallest scale. On a touch screen the chat starts closed, which leaves the bottom left to the
  thumb, and the bag's and the menu's buttons sit along the bottom, in the middle, clear of the
  attack button.
- A canvas brings up no keyboard, and a phone can't type into the login or the chat yet, which
  leaves it playing offline.
- A touch that lands and lifts between two of the game's frames isn't seen, as raylib's touch points
  are read once a frame. A person's taps are longer, and a script's have to be.

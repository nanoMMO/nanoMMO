# 58. Phones lay the HUD out in landscape, and type through the page's own text field

## Status

Accepted

## Context

Episode 110 gave the browser's client touch controls
([0057](0057-phones-play-the-browsers-client-with-a-floating-stick-taps-and-an-attack-button.md)),
but the HUD kept a computer's places, laid out along edges that are wider than a phone's at the
interface's smallest scale, 0.75. On a touch screen the chat started closed and the quests stayed
off the screen, to keep clear of the thumbs. A phone's notch, rounded corners and home bar covered
the screen's edges, and a canvas brings up no keyboard, which left the login and the chat without
words and a phone playing offline.

Episode 111 laid the HUD out for a phone held on its side, and gave it a way to type.

## Decision

- **Landscape alone.** The HUD and the windows are laid out for a wide screen, and a phone held
  upright gets a card asking for it on its side.
- **A layout and safe areas.** `LayOut` (`client/ui/layout.h`) places each piece of the HUD, where it
  was on a computer and in a phone's own places on a touch screen, inside the safe area the page
  reads from `env(safe-area-inset-*)`, with its canvas under the notch. On a phone the chat's, the
  bag's and the menu's buttons are in a row under you, the chat opens under them, the compass fits
  between you and a smaller minimap, and the bottom corners are the thumbs'.
- **The page's own text field.** On a touch screen the seven text fields tell the page their
  places, and the page's `touchend` listener focuses its own `<input>`, across the top, inside the
  tap, which is when a phone opens its keyboard. What's typed goes back to the field, and Enter or
  Done ends it.

## Alternatives considered

- Portrait as well. It's a second layout, for a world drawn wide, and phone MMOs play on their side.
- Focusing a hidden `<input>` from C++ when a field is clicked. The focus comes a frame after the
  tap, and phones open a keyboard for a focus inside the tap alone.

## Consequences

- The client runs on a phone's browser, offline or through the gateway, and an Android or iPhone app
  that shows the same client takes the same layout and, in a page, the text bar.
- The HUD's pieces take their places from the layout, and a new piece goes in `LayOut` too, with its
  size, and `layout_test` lays it out on four phones.
- A phone's canvas has one pixel per CSS pixel, as a computer's browser has, which is soft on a
  phone's screen. More would cost a phone its frame rate, so it's measured before it changes.

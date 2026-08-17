# Vail MIDI Adapter For Digispark

This is a small Vail USB MIDI adapter for a Digispark / ATtiny85. It works without browser focus, gives you a local sidetone on `P1`, takes WPM from Vail over `CC1`, and can come up in paddle or straight-key mode. In paddle mode the local sidetone has its own keyer, which is rather the point. In straight mode it behaves in the obvious unromantic way and simply keys the line. If you want to hear the local oscillator instead of the browser's approximation of one, set TX volume to `0` in Vail and leave RX above `0`. That way you still hear received audio from the browser, but transmit timing is judged from the thing under your fingers rather than from whatever the tab, scheduler and USB stack felt like doing.

Pins:

- `P2` = dit
- `P0` = dah
- `P1` = sidetone / LED

User settings live in `user.h`:

- `USER_ACTIVE_BUZZER`
- `USER_DEFAULT_PADDLE`

If `USER_DEFAULT_PADDLE` is `1`, it starts in paddle mode and a long hold on either input at power-up switches it to straight key mode. If it is `0`, it simply starts in straight mode.

<p align="center">
  <img src="docs/howto.webp" alt="Wiring and startup howto" width="1000">
</p>

## Why This Exists

The idea was simple enough: can one get the useful bits of MIDI on a Digispark, rather than pretending to be a USB keyboard and hoping the browser still has focus. In practice, yes. MIDI over V-USB on a low-speed USB 1.1 device is not really within spec, which is already a slightly comic place to begin, but it still behaves better with Vail than the keyboard approach. No focus nonsense, no stray keypresses into whatever window happened to be in front, and a proper local sidetone rather than waiting for the browser to notice.

The useful part of MIDI here is not sophistication. It is restraint. Vail sends note events for the paddles and one `CC1` value for WPM. That is enough to avoid the keyboard hack, enough to let the browser stay in the background, and enough to keep local timing local. The code is therefore deliberately not a valid MIDI parser in the grand civilised sense. It does not do realtime bytes. It does not do running status or continuation. It expects the messages Vail actually sends, and ignores the rest. That is not elegant, but it is honest, keeps the code size down, and is the only reason this still fits in the bloody thing.

## Notes From The Trenches

Most of the work was not in getting USB to enumerate. Enumeration is merely the opening act. The actual labour was in fighting the timer choices, the flash limit, and the awkward fact that a keyer has to feel right, not merely compile. The stock Digistump core uses `Timer1` for `millis()`, which means the obvious thing to do for local tone generation is also the wrong thing to do. Touch the wrong timer and the WPM quietly goes off into the weeds. The first symptom is usually that everything sounds a little lazy. The second is that one realises the LED is wrong as well, at which point the matter becomes harder to ignore.

We came uncomfortably close to cannibalising the vendored Digistump core to steal a timer back, and for a brief and foolish moment it even seemed reasonable to make the USB side help with PWM tone generation. One can always dig oneself further down if sufficiently determined. In the end the sane answer was to leave the core alone, use the other timer, and accept that the design had to bend around the stock board package rather than the other way round.

Getting the keyer right was its own small punishment. The USB poll path is slow enough to matter, the flash space is tight enough to punish every misplaced abstraction, and a keyer that is technically correct but feels wrong is no use to anyone. A strict implementation that misses the operator's timing by a whisker is still wrong. So the code is rough on purpose. It does just enough, in just enough space, to be usable, and it does not pretend to be more principled than it is.

There is probably something faintly Sisyphus-like in optimising an ATtiny85 for days on end just to save two dollars on a separate keyer interface. One pushes a very small rock up a very petty hill, then shaves three bytes off a parser and calls it progress. Still, the rock is now at the top, more or less. It keys Vail, it gives a local sidetone, it honours WPM, it can start as straight or paddle, and it manages all that on a device with barely enough room for its own bad decisions.

<p align="center">
  <img src="docs/Sisyphus.webp" alt="Sisyphus comic crop" width="1000">
</p>
<p align="center">
  <sub><a href="https://existentialcomics.com/">https://existentialcomics.com/</a> was actually right.</sub>
</p>

## Build

- install `Digistump AVR Boards`
- open `cw-digispark-vail-midi.ino`
- pick `Digispark (Default - 16.5mhz)`
- hit upload, then plug the board in when Micronucleus asks

# Custom handwired Compaq 11800 qmk firmware

In this version, I cut the original traces and handwired the matrix. I’m using an STM32 Black Pill and a 16-channel analog MUX.

Wiring diagram:

![wiring](https://raw.githubusercontent.com/vuckale/compaq_mx_11800_qmk_via/refs/heads/main/handwired/docs/overview1.png?raw=true)

Just for reference (don’t try to zoom in; use the wiring diagram instead).

![reference photo](https://raw.githubusercontent.com/vuckale/compaq_mx_11800_qmk_via/refs/heads/main/handwired/docs/overview2.jpg?raw=true)

## Trackball diagnostics

The VIA keymap has an optional diagnostic build that prints what the trackball reports. Use it after swapping the trackball or changing its wiring, or if the pointer hitches.

```
qmk compile -kb vuckale/compaq_mx_11800_qmk_via/handwired -km via -e TRACKBALL_DIAG=yes
```

Flash it, open `qmk console` or QMK Toolbox and roll the ball. Once a second, while the ball moves, it prints a line like this:

```
tb res=4/mm scale=1:1 rate=100 | polls=160 err=0 ovf=0 moves=88 odd=76 max=7,4 sum=354,-166
```

| Field | Meaning |
|---|---|
| `res`, `scale`, `rate` | Resolution, scaling and sample rate the trackball says it uses |
| `polls` | Reads per second |
| `err` | Failed reads. Each one drops movement and causes a small hitch. Should be 0. |
| `ovf` | Readings too large for the protocol. Should be 0. |
| `moves` | Reads with movement |
| `odd` | Moves with an odd value. 0 while rolling slowly means the trackball doubles its counts to fake a higher resolution. |
| `max`, `sum` | Largest and total movement on X and Y |

Measured on the original Compaq trackball: 4 counts/mm native (it ignores requests for 8), real counts (not doubled), about 160 reads per second, no errors or overflows.

This build moves the keyboard onto a shared USB endpoint to make room for the console, so the keyboard won't work in a BIOS or boot menu. Flash the normal build when you're done.

<img width="1280" height="800" alt="Remote Screen 2026-11-30 15 10 36" src="https://github.com/user-attachments/assets/0bf70b20-9ceb-4be9-90f8-8f22ca690516" />
# Corpsegnawer

A distortion pedal for the Akai MPC, modelled part by part on the 1978 box that gets named after a
rodent. Three controls and a footswitch, as on the original: **DISTORTION**, **FILTER**, **VOLUME**
- plus a clipping switch, and a display the real one never had.

![Corpsegnawer](docs/screenshot.png)

The name and the artwork are ours. The circuit is not a secret and never was - it has been published,
analysed and cloned for forty years - but the name and the graphics on the real one belong to its
makers, so this wears its own.

## What it is

Four blocks, same as the box:

1. **The clipping amplifier.** One op-amp, non-inverting, with the distortion pot as its feedback
   resistor. Gain runs from unity to about 2300 - 67 dB.
2. **The diodes.** Two of them straight to ground through a 1 k resistor, clipping hard. Which two
   is the **CLIPPING** switch, and it is the whole of the difference between the standard pedal and
   the hot-rodded one: silicon, or a pair of red LEDs.
3. **The filter.** A passive one-pole low-pass, and it works backwards: turn it up and it gets
   darker.
4. **The output.** A buffer and a volume pot.

What gives the pedal its voice is not the clipping - everything clips - but what it amplifies
*before* it clips. The gain-setting leg of the op-amp is two RC branches in parallel, so the gain
is a staircase rather than a flat boost:

| | gain at full distortion |
|---|---|
| DC | unity |
| 60 Hz | about 46 dB |
| 1.5 kHz and above | about 66 dB |
| past 16 kHz | falling again |

Bass is hardly amplified at all. That is why it stays tight and articulate where a flat-gain clipper
turns to mud, and it is the single most important thing to get right. The two corners come from
47 Ω with 2.2 µF and 560 Ω with 4.7 µF - note which resistor goes with which capacitor, because the
obvious pairing is the wrong one and gets the corners an octave and a half out.

The op-amp in the original is a slow part, and that is not a flaw to be modelled away: it cannot
swing faster than about 0.15 V per microsecond, so every clipped edge leaves as a ramp rather than a
step. It is most of why the pedal sounds warm instead of fizzy. Here it is modelled as a saturating
integrator, which gives both the slew limit and the bandwidth above it from one expression and keeps
the join between them smooth.

## The controls

| | |
|---|---|
| DISTORTION | the feedback resistor, unity to 67 dB, on an audio taper |
| FILTER | backwards, as on the box: fully anticlockwise is open at 32 kHz, fully clockwise closes to 475 Hz |
| VOLUME | output level |
| CLIPPING | silicon or LED - see below |
| footswitch | in or out. Bypass is bit-exact, and the circuit keeps running behind it so stepping on the switch does not drop a half-charged coupling capacitor into the signal |

The three knobs read as a clock face, 0 to 10, because that is what the markings on a pedal mean.

Full scale is taken as one volt, which puts a track at a sensible level into the input: around
-12 dBFS lands where a guitar does. Hotter than that and it behaves exactly as the real one does with
a hot signal in front of it, which is to say it does not stay clean.

## Silicon or LED

The only thing the switch changes is the pair of diodes, which is the only thing the hot-rodded
version of the real pedal changes either. Silicon starts conducting around half a volt; a red LED
does not get going until nearly two. Measured here, with the op-amp swinging three volts:

| | clips at | against silicon |
|---|---|---|
| silicon | 0.62 V | - |
| red LED | 1.90 V | 9.7 dB louder |

Louder is only half of it. Because the LED does not conduct until so much later, small signals pass
it untouched where silicon is already squashing them - at half a volt in, silicon gives 0.449 V back
and the LED gives the whole 0.5 V. So it is less compressed and harder-edged, with the dynamics left
in. Both are solved from the diode equation rather than drawn as curves, so the knee is the part's
own.

**It is loud.** At full volume in LED mode the output goes past 0 dBFS, which is what the real one
does into a line input too - its volume control is not meant to live at ten. Turn it down.

## Oversampling

Eight times, three halfband stages. Hard clipping makes harmonics without limit and the ones past
Nyquist fold back as mistuned rubbish, so they have to be made somewhere there is room for them.

Two things cost more than they look:

- The diodes **re-sharpen** what the slow op-amp just smoothed. The op-amp's edge takes 40 µs; the
  part of it between the diodes' two thresholds takes about 8 µs, which is barely one sample even at
  four times. So the clipper is the thing that sets the oversampling, not the op-amp.
- A **hard rate clamp** for the slew limit is a trap. It puts a corner in the waveform at whichever
  sample instant the clamp lets go, and a corner pinned to the sample grid is a discontinuity that
  oversampling cannot resolve. Measured on a full-distortion sine it aliased 18 dB worse than the
  saturating integrator that replaced it.

With the integrator, antiderivative anti-aliasing on the diode curve and three halfband stages,
aliasing sits about 40 dB below the signal and its harmonics - 42 dB below in the first five kHz.

## The display

A pedal has no display, but a screen this size may as well say what it is doing. It is a dot-matrix
panel: one parameter per character cell, each holding an index into a strip of 64 glyphs, drawn dot
by dot with the unlit dots left visible - without those it looks like text on a dark rectangle
rather than a display.

The cells have to be announced to the host with `audioMasterAutomate` or the screen keeps drawing
the old ones, and that is a host callback with no business on the audio thread, so it happens on a
thread of its own sixteen times a second. Touch a control and it names it and shows its value; leave
it alone for two and a half seconds and it goes back to the name of the pedal. The clipping pair
keeps the right-hand end of the lower line either way.

## Cost

Around 2.4% of one core of this desktop for a stereo instance - call it a fifth of one core on an
MPC One. Measured on a shared machine, so treat it as a band rather than a figure. The halfband
coefficients are symmetric and the loops use that, which is worth a fifth of the total on its own.

## Credits

The clipping switch is `switch_toggle_left_right.knob` (2023) from g200kg's KnobGallery, released
under CC0 / public domain. CC0 asks for nothing, but it is recorded here anyway: knowing where a
piece of art came from is worth more than the licence strictly requires.

## The skin

Black enclosure, white screen printing, and a fluorescent display in the blue-green every such
display has ever glowed. Every colour the generator draws with comes from `THEME` at the top of
`skin-src/layout.py`, so a different pedal is a different palette and a different page rather than a
different drawing program. The widget kinds the layout can place are listed in the docstring there:
knobs, boxed labels, a recessed bezel, a character display, a two-position switch and a footswitch.

`SWITCH_STYLE` picks how the clipping switch is dressed: `art` uses a ready-made film strip, and
`bat`, `lamps` and `slide` are drawn from the theme's colours. A ready-made strip is fixed pixels
and will not follow a palette change; a drawn one will. `SWITCH_SCALE` enlarges a strip that was
downloaded too small - the firmware never scales an image, so the choice is to re-render the source
bigger or to resample here, and past about 1.8x the resampling shows.

An image whose size is smaller than its entry's bounds is **not** placed where a centred composite
would put it; the discrepancy measured about 13 px. Every control image is therefore generated at
exactly the size of its bounds, which removes the question - wherever the firmware anchors it, the
answer is the same.

### A painted face

`BACKGROUND` names a finished image to use as the pedal face instead of drawing one. The generator
still prints the silkscreen on top of it, so moving a control in `layout.py` moves its marking with
it rather than stranding it where it was painted - a face painted against an older layout wants its
old printing cleaned off first. Three settings exist for fitting a painted face to the controls:

| setting | what it does |
| --- | --- |
| `BG_ART_RECT` | the painted area inside the enclosure, for the two below |
| `BG_ART_PAN` | pans the artwork inside that rectangle, zooming just enough that it still bleeds to every edge, so no black strip opens at the side |
| `FACE_SHADOW` | `(y0, y1, strength)`, darkens a full-width strip; reads as the display casting a shadow |
| `SWITCH_BACKING` | `vignette`, `washer` or `plate` behind the switch |

All four were written to rescue a toggle that had landed on the brightest part of a painted face
and vanished. None of them is in use, because the better answer turned out to be moving the switch
to the top of the enclosure where the paint is bare - which is where a pedal with a clipping mod
puts it anyway. They are kept for the next face that needs them.

`BARE_KNOBS` drops the caption strip and the numeric readout from every knob, which is what freed
the top strip for the switch. A pedal has neither: the marking is silkscreened on the enclosure and
the setting is read off the pointer. The display names the control and shows its value while it is
being turned, so the numbers were saying it twice.

## Installing

Copy the plugin folder into a `VST2 Plugins` folder on a drive. The zip attached to each release
contains both arm32 and arm64 builds, so it runs on Gen1 and Gen2 hardware.

Needs MPC OS 3.10.1 or later, with External plugin support switched on under
Preferences → Enhancements (Beta).

## Building

This is a plugin for [Akai's MPC Plugin SDK](https://github.com/akaipro/mpc-plugin-builder-sdk).
The SDK holds the build scripts; this repository holds only the plugin. To build it, put this
folder inside a checkout of the SDK and build from the SDK's root:

```
git clone https://github.com/akaipro/mpc-plugin-builder-sdk
git clone https://github.com/ericscorpse/corpsesoniq-corpsegnawer mpc-plugin-builder-sdk/plugins/Corpsegnawer
cd mpc-plugin-builder-sdk
python3 tools/build.py plugins/Corpsegnawer
python3 tools/package.py plugins/Corpsegnawer
```

`build.py` compiles for both arm32 and arm64 and `package.py` writes the installable zip to
`plugins/Corpsegnawer/dist/`. A prebuilt zip is attached to every release here, so building is
only needed to change something.

The skin is generated: `skin-src/make_skin.py` draws every image and writes `skins/`. Run
`skin-src/build_skin.sh` after changing `skin-src/layout.py`.

## What is not here

Germanium clipping, which clips earlier still and squashes harder, and lifting the diodes out
altogether for a clean boost. Both are a third and fourth entry on the clipping switch and a line of
constants each in `src/rat.h`, next to the two that are already there. Also the Ruetz mod, which
changes the gain leg rather than the diodes.

## License

MIT, see `LICENSE`. The name and the artwork are ours;
the code is yours to reuse.

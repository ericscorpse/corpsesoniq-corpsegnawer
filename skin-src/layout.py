#!/usr/bin/env python3
"""Corpsegnawer's screen: one page, laid out as the pedal is.

Black box, white silkscreen, three knobs under their boxed names, a clipping switch and a
footswitch. The one thing the real box has not got is the display, and that is there because a
pedal with a screen this size may as well say what it is doing.

THEME is read by make_skin.py. Everything it draws takes its colours from here, so a new pedal
is a new palette and a new page rather than a new drawing program.

Control kinds:
  ("knob",   param, x, y, cell_w, size, caption)   caption "" to leave it off
  ("frame",  text, x, y, w, h, size, colour)       a boxed word printed on the panel
  ("note",   text, x, y, size, colour, weight, anchor)
  ("bezel",  x, y, w, h)                           a recessed window for the display
  ("vfd",    first_param, x, y, cols, rows)        a character display, one parameter per cell
  ("stomp",  param, x, y, w, h)                    footswitch: one button, tap to toggle
  ("toggle", param, x, y, w, h, [off_label, on_label])    a two-position switch
"""

W, H = 1280, 628
CAP_H = 24
VAL_H = 30
BARE_KNOBS = True       # no caption strip, no numeric readout - the display says both
FADER_W, FADER_H = 56, 160          # unused here; the skin generator expects them

# --------------------------------------------------------------------------------- the theme
# A black enclosure with white screen printing, the way the box it is modelled on is finished,
# and a fluorescent display in the blue-green every such display has ever glowed.
THEME = {
    "bg":         (10, 10, 11),      # the screen behind the pedal
    "panel":      (26, 26, 28),      # the enclosure
    "panel_edge": (176, 178, 182),   # its machined edge
    "white":      (238, 240, 243),   # the silkscreen
    "muted":      (138, 140, 145),
    "accent":     (228, 231, 236),   # the knob indicator: white, not a colour
    "accent_dim": (92, 94, 98),
    "accent_dark": (54, 56, 60),     # the unlit part of a knob's arc
    "amber":      (255, 214, 64),
    "knob_face":  (38, 38, 41),
    "knob_inner": (26, 26, 29),
    "knob_ring":  (120, 122, 127),
    "lamp":       (96, 255, 150),    # the footswitch lamp stays green: it is an LED
    "vfd_on":     (150, 255, 232),
    "vfd_off":    (26, 52, 48),
    "vfd_bg":     (7, 16, 15),
    # The artwork behind the page. Dimmed hard: it is a backdrop, not the subject.
    "backdrop":     "art/corpsegnawer.jpg",
    "backdrop_dim": 0.38,
    "backdrop_y":   0.85,
}

PED_X, PED_Y, PED_W, PED_H = 400, 10, 480, 608

KNOB = 112
CELL = 148
COL = [PED_X + 16, PED_X + 166, PED_X + 316]     # three columns, 16 px margins either side

SWITCH_STYLE = "art"      # "art", "bat", "lamps" or "slide"
SWITCH_ART   = "art/switch_toggle.png"
SWITCH_SCALE = 1.45       # the downloaded art is tiny; past ~1.8x it looks soft
SWITCH_BACKING = None     # None, "vignette", "washer" or "plate"

# A hand-painted face, used as-is. The controls are still drawn on top at their real
# places, so the generator stays in charge of where everything sits.
BACKGROUND    = "art/bg_pedal.png"
BG_ART_RECT   = (404, 368, 876, 615)   # the painted area inside the pedal body
BG_ART_PAN    = (0, 0)                 # the toggle is off the artwork now, so leave the framing alone
FACE_SHADOW   = None                   # (y0, y1, strength) strip shadow, if the art ever needs one

VFD_COLS, VFD_ROWS = 12, 2
VFD_CW, VFD_CH = 32, 46


def pedal_tab():
    t = {"name": "PEDAL", "fn": 0, "bg": "bg_pedal.png", "panels": [], "controls": []}
    c = t["controls"]

    # The panel is the pedal body. An empty title leaves the generator's heading off, and the
    # names are the Q-Link bank: knob 13 is Distortion, 9 Filter, 5 Volume, 1 Clipping.
    t["panels"].append(("", (PED_X, PED_Y, PED_W, PED_H),
                        ["Distortion", "Filter", "Volume", "Clipping"]))
    # A second bank column so the footswitch has a knob too. Title None means it is only a
    # Q-Link grouping and nothing is drawn for it.
    t["panels"].append((None, (PED_X, PED_Y, PED_W, PED_H), ["Pedal"]))

    for x, name in zip(COL, ("DISTORTION", "FILTER", "VOLUME")):
        c.append(("frame", name, x, PED_Y + 78, CELL, 38, 19, "WHITE"))

    # Captions left empty: the boxed names above are the markings.
    c += [("knob", "Distortion", COL[0], PED_Y + 124, CELL, KNOB, ""),
          ("knob", "Filter",     COL[1], PED_Y + 124, CELL, KNOB, ""),
          ("knob", "Volume",     COL[2], PED_Y + 124, CELL, KNOB, "")]

    bez_w = VFD_COLS * VFD_CW + 36
    bez_x = PED_X + (PED_W - bez_w) // 2
    c.append(("bezel", bez_x, PED_Y + 242, bez_w, VFD_ROWS * VFD_CH + 24))
    c.append(("vfd", "Cell 0", bez_x + 18, PED_Y + 254, VFD_COLS, VFD_ROWS))

    if SWITCH_STYLE in ("bat", "art"):
        # A bare toggle wears no words, so the panel carries them - which is how a pedal with a
        # clipping mod is actually silkscreened. The bounds are far wider than the switch so
        # there is something finger-sized to hit; the image is centred inside them.
        # The switch art is centred on its bezel, so putting the bounds' centre on the label
        # line puts the switch on it too. 400 is the line; the bounds are only a hit target.
        # Top of the enclosure, on bare paint, clear of the artwork - where a pedal with a
        # clipping mod puts it. The bounds are a finger-sized hit target; the image is the
        # same size as the bounds, which is the only way the firmware places it exactly.
        c.append(("toggle", "Clipping", PED_X + (PED_W - 200) // 2, PED_Y + 12, 200, 56,
                  ["SILICON", "LED"], SWITCH_STYLE, SWITCH_ART))
        c.append(("stomp", "Pedal", PED_X + (PED_W - 150) // 2, PED_Y + 436, 150, 164))
    else:
        c.append(("toggle", "Clipping", PED_X + (PED_W - 230) // 2, PED_Y + 366, 230, 92,
                  ["SILICON", "LED"], "lamps"))
        c.append(("stomp", "Pedal", PED_X + (PED_W - 150) // 2, PED_Y + 462, 150, 142))
    return t


def tabs():
    return [pedal_tab()]


TABS = tabs()


def int_steps():
    """No stepped integer controls on the face: three pots and two switches."""
    return {}


def is_bipolar(name):
    """Nothing on this pedal goes either side of a centre: all three are pots that open up."""
    return False

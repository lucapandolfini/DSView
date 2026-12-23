![DreamSourceLab Logo](DSView/icons/dsl_logo.svg)

# DSView: lucapandolfini edition

[![Build](https://github.com/lucapandolfini/DSView/actions/workflows/build.yml/badge.svg)](https://github.com/lucapandolfini/DSView/actions/workflows/build.yml)
[![Release](https://img.shields.io/github/v/release/lucapandolfini/DSView?include_prereleases&label=release)](https://github.com/lucapandolfini/DSView/releases)
[![License: GPL v3+](https://img.shields.io/badge/license-GPLv3%2B-blue.svg)](#copyright-and-license)

DSView is the GUI for the logic analyzers and oscilloscopes made by
[DreamSourceLab](https://www.dreamsourcelab.com) (DSLogic, DSCope), based on the
[sigrok project](https://sigrok.org). This repository is an extended DSView,
currently at **version 1.6.3**: it adds faster ways to move through a long capture, a search for events
and states with timing conditions, clearer logic traces, cursor and measurement
tools, more protocol decoders (among them a 65C02 CPU bus decoder), a
command-line tool for scripts and AI agents, and Linux packaging that installs
and uninstalls cleanly.

**[Download the latest build](https://github.com/lucapandolfini/DSView/releases)**:
Linux (`.deb` and AppImage) and Windows (installer and portable zip). The
window title and the About dialog show the fix revision of the build, e.g.
"v1.6.3-Fix-v2".

## Contents

- [Highlights](#highlights)
- [Moving through a capture](#moving-through-a-capture)
- [Logic trace display](#logic-trace-display)
- [Event and state search](#event-and-state-search)
- [Trigger setup](#trigger-setup)
- [Editing a capture](#editing-a-capture)
- [Protocol decoders](#protocol-decoders)
- [Oscilloscope](#oscilloscope)
- [Command line and AI agents](#command-line-and-ai-agents)
- [Files and sessions](#files-and-sessions)
- [Languages, themes and texts](#languages-themes-and-texts)
- [Installation and packaging](#installation-and-packaging)
- [Reliability fixes](#reliability-fixes)
- [Where this tree comes from](#where-this-tree-comes-from)
- [Building from source](#building-from-source)
- [Status](#status) · [Useful links](#useful-links) · [Copyright and license](#copyright-and-license)

## Highlights

| Feature | What it does |
|---|---|
| **Time bar** | The whole capture above the ruler: click, drag or scroll to move through it. |
| **Fit, Begin, Trig Pos, End** | Fit every channel in the window; jump to the start, the trigger or the end. |
| **Event and state search** | Find edges, bus values and pulses with conditions on what happens around them, with timing for every match. |
| **Trigger dock** | Simple, Advanced and Serial as three clear choices, a line saying what the trigger fires on, trigger keys on the channel headers, and a hex value for a parallel bus. |
| **High/low trace colours** | Low and high levels in their own colours, shaded high areas, buses in their decoder's colour. |
| **Cursor bands** | Δt and frequency between each pair of cursors; delete the data before or after a cursor. |
| **Decoders** | Pin decoders on top, show or hide them with one click, copy decoded values, export between cursors, search every column; parallel buses decode over twice as fast. |
| **65C02 decoder** | Bus cycles and disassembly for the WDC W65C02S and 6502. |
| **Oscilloscope** | Histograms, channel-to-channel measurement, reference waveforms, persistence, more math. |
| **`dsview-cli` and MCP server** | Capture without the GUI, as JSON, or let an AI assistant capture and decode. |
| **Linux packaging** | `make deb`, `make uninstall`, `.dsl` file association and icon, udev access that works over SSH. |

Unless stated otherwise, settings are under **Display → Options**, every new
setting is remembered between sessions, and all new UI text is in English,
German and Chinese.

The screenshots compare the [Schildkroet fork](https://github.com/Schildkroet/DSView)
(the tree this one was re-forked from) with this tree on the same capture, a
65C02 bus sampled at 20 MHz. The Schildkroet fork has no 65C02 decoder, so for
the pictures it was added to that fork's build.

---

## Moving through a capture

### Time bar: the whole capture above the ruler

A thin bar above the time ruler (logic mode) stands for the whole capture. A
blue box marks the part shown in the window; it stays a few pixels wide however
far you zoom in. The bar also shows the trigger (red line with a flag), the
cursors in their colours, and how much of the capture has been received: the
received part is darker, which shows while a capture runs or after it was
stopped early.

- **Click**: centre the view on that point; keep the button down to drag on
  from there.
- **Drag the blue box**: scroll, holding the point you grabbed.
- **Wheel**: zoom, around the pointer while it is over the box, around the
  middle of the view elsewhere.
- **Right-drag**: zoom to the span dragged over, as on the waveform.
- **Double-click**: show the whole capture; double-click again to go back to
  the zoom you had, centred where you clicked.
- Hovering shows the time under the pointer, counted as on the ruler (from the
  trigger, or from the capture start, see **Count time from**), or the sample
  number when the ruler shows samples.

Clicking and dragging keep the zoom as it is. **Time bar (whole capture, above
the ruler)** in the Logic Analyzer group turns the bar off; it is on by default.

![Time bar to browse across the acquisition](doc/changelog/dsview-timebar.png)

### Fit: every channel in the window

The **Fit** toolbar button (logic mode), also in the **Display** menu as
"Shrink all channels to fit the window", picks the largest vertical zoom, never
above normal size, at which every enabled channel and decoder fits without
scrolling. Below normal size the gaps between channels shrink first, then the
rows. Names and decoded values keep full size while the rows have room, then
shrink, and below 6 pt they are hidden rather than overlapping. The vertical
zoom now goes down to 0.15 of normal size (it stopped at 0.5), and the rows
really get smaller.

![The Schildkroet fork shows the first channels only; after Fit, this tree shows all 31 channels and the 65C02 decoder](doc/changelog/fit.png)

### Begin, Trig Pos, End

Three toolbar buttons after Fit (logic mode) move the view and keep the zoom:

- **Begin**: the first sample at the left edge.
- **Trig Pos**: the trigger position (the 0 of the ruler) in the middle of the
  view; without a trigger, the first sample.
- **End**: the last sample received at the right edge, also while a capture
  runs or after it was stopped early.

In a narrow window they move into the toolbar's overflow (») with Fit, and work
from there.

![The logic toolbar of the Schildkroet fork, and of this tree with Fit, Begin, Trig Pos and End](doc/changelog/toolbar.png)

### Keyboard and mouse

- `]` zooms in, as the Left arrow key does, and `[` zooms out, as the Right
  arrow key does; the arrow keys still work. `F` zooms out to show the whole
  capture (horizontally; the Fit button fits the channels vertically).
- `Ctrl+Shift+wheel` zooms the traces vertically, and the trace font size can
  be set; both are remembered.
- Smooth scrolling on high-resolution mice and touchpads.
- A right-drag of 2 px or less counts as a click, not a zoom.

---

## Logic trace display

### Logic trace colours

- **High level color** and **Low level color** draw the high and low parts of
  logic traces in their own colours, as PulseView does. Each level has its own
  switch and colour picker; a level switched off keeps the channel colour, so
  you can colour just one of them.
- **Fill high areas** shades the area under high pulses, in a colour that can
  be transparent.
- **Reset colors** restores the defaults. Picking a colour also switches it on.
- **Bus channels in decoder colors**: channels that a decoder groups into a bus
  take the colour of that bus's decoded data, e.g. A0–A15 take the colour of
  the 65C02 "Address bus" row (colour strip and waveform edges; the numbered
  box keeps the probe wire colour). Only decoders that declare channel groups
  are affected (see [Display hints for decoder authors](#display-hints-for-decoder-authors)).
- Adjustable **signal line width** and optional **divider lines** between
  channels.

![Logic traces in the channel colour in the Schildkroet fork; in this tree the low level is grey and the high areas are shaded](doc/changelog/trace-colors.png)

### Waveform view

- **Show sample points when zoomed in**: a dot at every sample on logic traces
  once zoomed in far enough; the same switch controls the oscilloscope's dots.
- **Vertical line at mouse position**: the dashed guide line that follows the
  mouse can be switched off (on by default).
- **Highlight channel under mouse**: shades the row under the pointer.
- **Time between cursors (1-2, 3-4, ...)**: each cursor pair gets a shaded band
  and a label with Δt and the matching frequency.
- **Highlight trigger position**: the trigger as a solid red line with a flag.
- The trigger marker on the ruler is a thin band under the time labels instead
  of a box covering the label at the trigger, which now always reads "+0.00"
  (it sometimes said "-0.00").

![The trigger marker on the time ruler covers the +0.00µs label in the Schildkroet fork; in this tree it is a thin band under the label, with the trigger drawn as a solid red line](doc/changelog/trigger.png)

### Cursors

- Cursor labels are shaped like the measurement boxes: rounded boxes filled
  with the cursor's colour, slightly see-through, pointing at the cursor. The
  text is black or white, whichever reads better on the colour; the cursor's
  number is in a chip, and a small × turns into a red button under the mouse.
  The label under the mouse or being dragged turns lighter and opaque. The
  search marker (S) uses the same box, and the trigger band (T) has rounded
  ends.
- Labels that would overlap are drawn compact (number only); the one under the
  mouse, or being dragged, expands on top.
- Labels stay inside the ruler at either end, their pointer leaning towards
  the marker, instead of being cut off: the search marker (S) at the capture
  start shows its whole time, "-" included, when the time counts from the
  trigger.
- Labels are sized from the text actually shown; relative times used to be
  clipped.
- Clicking the ruler offers a rounded **+** button for a new cursor and a
  numbered chip per cursor, to move it there (right click: go to it).
- **Go to the search and trigger markers** (logic mode): the right-click
  selection on the ruler offers an **S** and a **T** chip after the numbered
  ones, and the Cursors list on the Measure panel has an S and a T row after
  the numbered cursors, with their times; each jumps to its marker. They
  appear while the marker is shown, in its colour (the search marker's grey
  follows the theme, and it turns blue on a match). From
  [mrehkopf/DSView#30](https://github.com/mrehkopf/DSView/pull/30), by way of
  the Schildkroet fork.

![Two cursors in this tree: rounded labels filled with the cursor colours, the cursor number in a chip, the 1-2 band and its Δt and frequency label](doc/changelog/cursors.png)

### Measurement

- The hover measurement box is a compact, see-through table that stays inside
  the view instead of being cut off at the edges.
- The manual measurements use the same box: counting edges shows Edges, Rising
  and Falling in columns, and edge to edge shows the time and, dimmed, the
  samples ("Time: +3µs +60 Samples").
- **Enable floating measurement** (Measure panel) also hides the width/period
  brackets on the channels, and is remembered.

![Hover measurement, edge count and edge-to-edge time: flat blue boxes in the Schildkroet fork, see-through tables in this tree](doc/changelog/measurement.png)

### Options dialog and units

- The Display Options dialog is laid out in two columns, so it fits on most
  screens without scrolling; on a narrow screen the columns stack again.
- Frequencies show "kHz" instead of "KHz"; hold-off times show µs/ms/s instead
  of uS/mS/S; "DBV" is "dBV" in all languages.
- **Count time from** (Logic Analyzer group) switches between the trigger (the
  default) and the capture start. From the capture start, the ruler, the cursor
  labels and the search marker (S), the cursor positions on the Measure panel,
  the time bar, the hover box and the search results show times and sample
  numbers from the first sample, without a "+". These match the timestamps in
  an exported VCD file (to its resolution), which has no trigger or cursors of
  its own. Oscilloscope mode always counts from the trigger. From
  [mrehkopf/DSView#32](https://github.com/mrehkopf/DSView/pull/32).

---

## Event and state search

The **Search** toolbar button (or **R**) opens a search bar under the
waveforms. Instead of one value per channel stepped through sample by sample,
it finds **events** (edges, a bus value at a strobe) and **states** (levels
that hold, with a minimum and maximum length), with **conditions** on what must
or must not happen before, after or during them. It runs in the background over
the whole capture and lists every match with its timing, so it also measures
setup and hold times, pulse widths and counts.

- Channel values `0`, `1`, `X` (don't care), `R`/`F` (rising/falling edge) and
  `C` (either edge).
- Bus values from a **Parallel** decoder in hex or binary with don't-care
  digits (`0x21XX`, `0b0010_XXRF`), comparisons (`!= 0xFF`, `< 0x8000`), ranges
  (`0x2100..0x213F`) and `changes`.
- Alternatives (or), and conditions that an event occurs, does not occur, or
  occurs at least / at most / exactly N times in a time window around the match
  (or between boundary events), or that a state holds or never holds there.
- A results list sortable by any column (time, duration, Δ to each condition's
  event, counts), with minimum, mean and maximum under it.
- The search is saved with the session (`.dsl` files and device profiles).

| To find | Search for |
|---|---|
| Writes to the PPU registers | event `/PAWR = F`, `PA = 0x00..0x3F` |
| /WE pulses shorter than 45 ns | state `/WE = 0`, at most `45ns` |
| Address setup before /WE falls | event `/WE = F`; condition: `A = changes` occurs from `-200ns` to `0`, Δ is the setup time |
| Gaps over 10 µs in bus activity | event `D = changes`; condition: `D = changes` does not occur from `1sa` to `10us` |

The full rules and more examples are in [doc/search.md](doc/search.md). The
engine is checked against a sample-by-sample reference implementation by the
test suite in `DSView/tests/search`.

---

## Trigger setup

### Trigger type and keys

- **Simple, Advanced and Serial** are three choices in the trigger dock, so
  the trigger type no longer depends on which tab is showing: a look at the
  serial settings doesn't switch a stage trigger to serial any more. On the
  demo device and in stream mode, Advanced and Serial are disabled with the
  reason below them, instead of a message box after the click.
- The serial trigger sends only its own settings; edits on the Advanced page
  used to leak into it.
- **Trigger keys**: Tab reaches the channel headers, where a frame marks the
  channel the keys act on, and screen readers hear its name and trigger. Up,
  Down, Home and End choose it; R, 1, F, 0 and C set a rising edge, high, a
  falling edge, low or either edge (the advanced trigger's letters), and X,
  Delete or Backspace clear it. A click on a header doesn't take the focus, so
  the main window's keys (F, R, ...) keep working.
- No dialog any more before a capture with a simple trigger on several
  channels (its "Don't Show Again" didn't stick).

### What the trigger fires on

- The dock says in words what will fire. For the simple trigger, its
  conditions, edges first, with a Parallel decoder's bus whose channels all
  have levels given as its hex value; **Clear all** beside it turns into
  **Undo** until the next trigger edit. For the advanced trigger, one line per
  stage, in a list that also picks the stage to edit; **+** and **×** at the
  end of a row insert a stage after it or remove it (Insert and Delete with
  the list focused), and the later stages move with their settings. For the
  serial trigger,
  what it reads, on which clock edge, and the value it waits for.
- The advanced and serial conditions can be set per channel, by name, in a
  grid with the channel headers' edge and level buttons: a stage's two
  patterns side by side, and Start, Stop and Clock on the serial page. R, 1,
  F, 0, C and X set a cell, and the arrow keys move through the grid. The
  codes can still be typed.
- The conditions set on the channel headers belong to the simple trigger;
  **Copy simple trigger to stage 1** turns them into the first stage's
  pattern. A stage that can't match any sample (a "doesn't match" pattern
  with no conditions, which the hardware never fires on) is called out in the
  stage list.
- The patterns are Pattern 1 and 2, the comparisons read "matches" and
  "doesn't match", and the counter starts at 1, as the hardware counts (a
  saved 0 loads as 1). A stage whose matches must come in a row shows
  how long they last at the sample rate of the next capture (**Duration**,
  "92ns at 250 MHz"; with an external clock, the rate set in Options), and so
  does its line in the stage list. A time typed there, such as 2.5 us or
  2.5u, sets the counter, rounded up to whole samples. The counter stays when
  the sample rate changes, so the duration follows the rate. (Measured
  upstream on a DSLogic U3Pro32: the stage counter takes counts above 65535;
  at 250 MHz a stage of 2,000,000 samples in a row, 8 ms, fired on a level
  held for 8.6 ms and one of 9 ms did not.) The serial page's Hex field can be edited and follows
  the binary value both ways.
- While a capture runs, and in loop mode, the dock is locked with a note
  saying why; Stop unlocks it at once. The mouse wheel scrolls the dock
  instead of changing the field under the pointer.
- The dock shows only what the chosen type uses, in one column, and keeps the
  same width in every type and language. The legend heads the stage and
  serial pages, and the fields, buttons and the headers' trigger buttons say
  what they do in tooltips and to screen readers.

From [mrehkopf/DSView#43](https://github.com/mrehkopf/DSView/pull/43),
[#48](https://github.com/mrehkopf/DSView/pull/48),
[#49](https://github.com/mrehkopf/DSView/pull/49),
[#50](https://github.com/mrehkopf/DSView/pull/50),
[#54](https://github.com/mrehkopf/DSView/pull/54) and
[#55](https://github.com/mrehkopf/DSView/pull/55).

### Parallel bus trigger

With a **Parallel** decoder set up, the trigger dock has a **Parallel bus**
section; without one, **Add a Parallel decoder...** sets one up. Choose the
bus, type a hex value (`0xA5`, or just `a5`) and press **Apply** or Enter. In
simple mode it sets the High/Low buttons of the bus's data channels; in
advanced mode it fills Pattern 1 or Pattern 2 of the selected stage. **Don't
care** sets those channels back to don't care. D0 is the decoder's D0, whatever
the order of the channels, and conditions on other channels, such as a clock
edge, stay as they are. The field reads the trigger back in hex, or shows
**Mixed** when the bus's channels hold edges or a mix of levels and don't-care
bits; an invalid value names the bit and channel at fault. The details are in
[doc/parallel-trigger.md](doc/parallel-trigger.md), and the conversion is
checked by the test in `DSView/tests/trigger`. From
[mrehkopf/DSView](https://github.com/mrehkopf/DSView).

---

## Editing a capture

### Delete data before or after a cursor

Right-click a cursor (logic mode), on its label on the ruler, its line over the
waveform or its tick on the time bar, for **Delete data before cursor n** or
**Delete data after cursor n**. DSView asks first, as it cannot be undone.

- The deleted part is freed and the timeline shrinks to the data that stays;
  the view stays on the same samples, zooming in to fit if needed.
- The trigger, the other cursors and the search mark move with the data, so the
  ruler reads the same times as before. A trigger in the deleted part is
  removed, and the ruler then counts from the first sample. Cursors in the
  deleted part are removed and the others renumbered.
- The decoders run again over what stays; a decode region moves with the data.
- The cut is rounded to a whole word of 64 samples, away from the cursor, so
  the cursor's sample always stays.
- Saving afterwards writes the shorter capture with the trigger moved to match.
  A file opened from disk is not changed until it is saved.
- If there is not enough memory for the copy that stays, nothing is deleted and
  DSView says so. The items are greyed out while a capture runs or data is
  being saved.

![Function to delete the data before or after a time marker](doc/changelog/dsview-delete-data.png)

---

## Protocol decoders

### Decoded data on the waveform

- Values that don't fit are shortened with "…" instead of cut off ("6F" used
  to show as "6"); hovering shows the full text.
- Row names ("Address bus", "Data bus", …) are drawn on top of the decoded data
  in a see-through box instead of being covered by it.
- The channel list next to a decoder's name shows compact ranges, highest first
  (`31,28-0`), or a count (`30 ch`) if they don't fit. It used to be garbled for
  decoders with many channels.

![The 65C02 decoder: in the Schildkroet fork the channel list is garbled and the data covers the row names; in this tree the row names sit on top of the data](doc/changelog/decoder.png)

### Show and hide decoders from the Decoders panel

Each decoder in the Decoders panel has an eye button in front of it, as
suggested in [DreamSourceLab/DSView#700](https://github.com/DreamSourceLab/DSView/issues/700).
A click hides the decoded data on the waveform, leaving one "Unshown" row, and
a second click shows it again, without opening the decoder's options. It hides
the decoders stacked on it too (the 24xx EEPROM on an I²C decoder, say); if
only some of them are hidden in the options, the eye stays open and hides all.
The decoder keeps decoding, so the decoding results list doesn't change.
The eye follows the eye buttons in the decoder's options and the shown state
read from a session file.

![Above, all decoders shown; below, after a click on the eye of the I²C decoder, I²C and the 24xx EEPROM stacked on it show one "Unshown" row each and the eye is closed](doc/changelog/decoder-eye.png)

### Pin decoders on top

Right-click a decoder in the channel list for **Pin to top** or **Unpin**.
Pinned decoders stay at the top while the other channels scroll under them,
with a divider and a shadow, and a pin icon after the name. The pinned state is
saved in session files.

![Channels scrolled down: the 65C02 decoder scrolls out of view in the Schildkroet fork and stays on top in this tree](doc/changelog/pinned.png)

### Copy and export decoded data

- Right-click a decoded value for **Copy annotation text** or **Copy with row
  name**. Zoomed out, the click picks the annotation you can actually see, not
  a start bit a pixel wide.
- The decoded data export can use a comma, semicolon, tab, pipe or space as
  **separator**, quotes fields as in RFC 4180, and can export **only between
  cursors**.

### Search in the decoders and their results

- The Decoders panel search also matches long names: "6502" finds the 65C02
  decoder.
- The search above the decoding results list searches **every column**, in
  time order (it used to search only the column clicked last). The list scrolls
  to the match, also sideways, and the waveform jumps to it. **Enter** finds the
  next match, case is ignored, and "Matching Items" shows the position, e.g.
  "3/12".
- Text with a dash, such as "RESET -> $E000", no longer freezes DSView, and the
  navigate button picks the right row while a search is active.

![Searching "NMI": no match in the Schildkroet fork; in this tree the list scrolls to the NMI entry in the Instructions column](doc/changelog/search.png)

### Faster decoding

The C code behind the decoders' `self.wait()` skips ahead 64 samples at a time
to the next sample where a condition can hold, and keeps conditions that a
decoder passes again instead of parsing them on every call. On a 50M-sample
capture, a 24-line parallel bus without a clock decodes in 6.9 s instead of
16.3 s, an 8-line one in 4.6 s instead of 9.4 s, and SPI with 6.7M clock edges
in 6.3 s instead of 7.7 s, with byte-for-byte the same results.
`DSView/tests/conditions` checks the new matcher against the old one.

### New decoders

- **65C02** (WDC W65C02S / 6502 CPU bus), unique to this tree: rebuilds one bus
  cycle per PHI2 period and disassembles the program, using SYNC to find
  instruction boundaries. Rows: Address bus, Data bus (opcode fetches, reads,
  writes), Instructions (with reset and interrupt events, including a reset
  that lasts to the end of the capture) and Warnings. Requires D0–D7, PHI2, RWB
  and SYNC; A0–A15, VPB, RESB and RDY are optional, and A0–A15 add instruction
  addresses and absolute branch targets. It uses the W65C02S opcode table
  (including RMB, SMB, BBR, BBS, WAI and STP); documented NMOS 6502 code decodes
  correctly, NMOS "illegal" opcodes don't. Option: **Sample point before PHI2
  falling edge (ns)**, default 30. It is pinned on top by default and always
  labelled "65C02".
- **MCP230XX** (Microchip I²C I/O expanders), **TMP112** (TI I²C temperature
  sensor), **I3C** (SDR mode), **SMBus/PMBus**, **SENT (SAE J2716)**,
  **DShot** and **HDQ**.
- **MAX7219** daisy-chain support, an optional **I²C glitch filter**, and a much
  faster **JTAG** decoder.
- Typo fixes in display strings of other decoders.

### Display hints for decoder authors

Decoders can set these optional class attributes in `pd.py`. Other sigrok front
ends ignore them, and a malformed hint is ignored with a warning in the log.

| Attribute | Example | Effect |
|---|---|---|
| `pin_on_top` | `pin_on_top = True` | Pinned on top when added, and when a session file doesn't record its pinned state. |
| `fixed_label` | `fixed_label = True` | Always labelled with its `name`; session labels are ignored and it can't be renamed. |
| `channel_colours` | `(('a', 'addr'), ('d', 'read'))` | Channels named prefix + digits (`a0`…`a15`) take the colour of that annotation class (needs **Bus channels in decoder colors**). |
| `annotation_colours` | `(('addr', '#80c8bd'),)` | A fixed colour for an annotation class, unless the user picks a colour for the decoder trace. |

---

## Oscilloscope

- **Histogram**: value and period histograms with jitter statistics.
- **Channel-to-channel measurement**: phase, delay and skew between two
  channels.
- **Reference waveforms**: freeze a channel and overlay it on the live view.
- **More math**: running integral, derivative, absolute value, square, signed
  square root, and moving-average low-pass and high-pass with a configurable
  window, alongside add/subtract/multiply/divide.
- **Persistence**: DPO-style display where earlier frames fade out over a
  configurable time, showing jitter and rare glitches.
- **Split channels**: each channel on its own row.
- **Y-scale reset**, a wider calibration range, sample points when zoomed in,
  faster drawing at long time/div, and a **demo oscilloscope device** to try the
  interface without hardware.

---

## Command line and AI agents

From [DreamSourceLab/DSView#899](https://github.com/DreamSourceLab/DSView/pull/899)
by Nishanth Menon; setup in [cli/README.md](cli/README.md).

- **`dsview-cli`** works DSLogic and DSCope devices without the GUI and prints
  JSON: `scan` lists devices, `info` shows channels, sample rates and trigger
  types, and `capture` records to a file (sample rate and count, channels,
  trigger; on a DSCope also volts per division, coupling and probe factor).
- **`dsview_mcp.py`** is an MCP (Model Context Protocol) server built on it, so
  AI assistants such as Claude Code can capture, decode and summarise signals.
  It needs the packages in `cli/requirements.txt`.
- On Linux and macOS, `make` builds `dsview-cli` into `build/bin` next to
  DSView; `make install` and the `.deb` install it in `bin` and the MCP server
  in `share/DSView/cli`. It finds the device firmware both when installed and
  from the build folder. The Windows builds and the macOS app don't include it.
- For use over SSH or from a service, add the user to the udev group (see
  [USB access on Linux](#usb-access-on-linux)).

---

## Files and sessions

- **`.dsl` file association**: the desktop entry offers DSView for `.dsl`
  captures, under its own MIME type (`application/x-dsview-capture`, a zip
  archive) instead of DSSSL stylesheets' `text/x-dsl`.
- <img src="DSView/icons/application-x-dsview-capture.svg" width="72" align="right" alt="The .dsl file icon: a page of red, yellow and green logic traces over a blue band with a white wave"> **`.dsl` file icon**: file managers show `.dsl` captures with a page of logic
  traces over the blue wave of the DSView icon, instead of a blank page or no
  icon. On Linux it is the MIME type's generic icon as well, as GTK otherwise
  takes the icon theme's blank page first; `make install` updates the MIME
  database and the icon cache, and `make uninstall` updates them again. The
  Windows installer associates `.dsl` files with DSView, with the same icon,
  so a double-click opens them (a task in the installer, on by default;
  uninstalling removes it).
- **Trigger in opened files**: a logic capture opened from a file always shows
  its trigger (marker, line, and the ruler counting from it). Whether it did
  used to depend on the build.
- **Re-saving keeps the trigger**: a full save of a loaded logic capture keeps
  its trigger position and original acquisition time instead of resetting them.
- **Decoder colours**: decoders on their default colour are saved as `default`
  instead of `#000000`, which reopened them black; older files are read
  correctly.
- The event/state search and pinned decoders are saved with the session.

---

## Languages, themes and texts

- **German translation**, and **Chinese** with clearer spacing and punctuation
  (by taotieren). The search dialog, the scope Function menu and the driver
  hints are translated in all three languages.
- Standard dialog buttons (OK, Cancel, Yes, No, Close, Save, Reset, Abort)
  follow DSView's language; in German they used to be English.
- **Catppuccin Latte and Frappé themes** alongside light and dark; tabbed
  right-hand docks, a reworked titlebar, clearer decoder colours, and an option
  to skip the save prompt on exit.
- Spelling and grammar fixed throughout the UI (Substract, suppport, setted,
  fullfill, scoll, defualt, …), and the fallback strings in the code match the
  language files.

---

## Installation and packaging

- **Qt6** (Qt5 still builds), with window dragging fixed on **Wayland**.
- **Continuous builds** for Linux (`.deb` and AppImage), Windows (portable
  zip and an Inno Setup installer that also stages the WinUSB driver binding, so
  a fresh Windows system detects the hardware without manual driver setup, and
  associates `.dsl` files with DSView) and macOS (a disk image with a
  self-contained app for Apple Silicon; see [macOS](#macos)).
  Every push to `master` builds all five; they are published only for a
  release, when a tag named after the version in CMakeLists.txt (e.g.
  `1.6.3-Fix-v1`) is pushed or the release is created on the Releases page.
- **`make deb`** builds a `dsview` package that installs under `/usr`, is
  versioned `1.6.3+fix<n>` so each release upgrades the previous one, lists the
  libraries it needs (via dpkg-shlibdeps), and reloads the udev rules on
  install. Removing it also clears the Python caches left in the decoder
  folder and in the Python the release `.deb` bundles in `/usr/lib/dsview`. It warns about libraries from `/usr/local` and about a `make install`
  copy that would be started instead of the package.
- **`sudo make uninstall`** removes what `make install` put on the system (the
  files in `build/install_manifest.txt`, the decoders' Python caches and the
  empty DSView folders), keeps and lists anything else, and keeps files that
  belong to an installed package. **`sudo make purge`** also deletes the DSView
  settings.
- `make install` puts the desktop entry under the install prefix
  (`/usr/local/share/applications` by default) next to the icons, instead of
  always in `/usr/share/applications`; the `.deb` and the AppImage still have
  it in `/usr/share/applications`. Its name matches the Wayland app id, so
  desktops such as COSMIC show DSView's icon in the taskbar.
- The build appends to `CMAKE_CXX_FLAGS` instead of overwriting it, and no
  longer forces `-std=c++11` / `-std=c99`.
- The window title, the About dialog and `DSView --version` show the fix
  revision (`DS_FIX_REVISION` in CMakeLists.txt), and the About dialog shows
  where this tree comes from.

### macOS

The disk image holds `DSView.app` for Apple Silicon Macs with macOS 15
(Sequoia) or later. Open it and drag DSView to Applications. The app carries Qt,
Python and every other library it needs, so nothing else has to be installed,
and the analyzers need no driver or rule on macOS.

DSView is not signed with an Apple Developer ID, which takes a paid Apple
membership, so macOS won't open a downloaded copy until you allow it. The app is
built from this repository's source by its GitHub Actions workflow. To allow it:

1. Open DSView from Applications. macOS says it could not verify that DSView is
   free of malware and doesn't open it. Close the message without deleting the
   app.
2. Open System Settings > Privacy & Security and scroll down to Security, which
   now mentions DSView. Click "Open Anyway". The button is only there for about
   an hour after you tried to open the app.
3. Confirm in the dialog that follows and enter your password or use Touch ID.
   DSView then starts.

macOS asks again for each new version you download. Instead of these steps you
can also remove the quarantine flag in a terminal:

```sh
xattr -dr com.apple.quarantine /Applications/DSView.app
```

If macOS says instead that DSView "is damaged and can't be opened", the
download is incomplete or was changed. Download it again.

`dsview-cli` is not in the app. From
[mrehkopf/DSView](https://github.com/mrehkopf/DSView) (#47, #52).

### USB access on Linux

The installed udev rule (`60-dreamsourcelab.rules`) gives the user logged in at
the machine access to the analyzer (`uaccess`), and members of one group access
without a local login, e.g. `dsview-cli` or the MCP server over SSH. Devices are
no longer world-writable (`MODE="0666"`). The group is `plugdev` by default
(Debian, Ubuntu); set it when building:

```sh
cmake -S . -B build -DDSVIEW_UDEV_GROUP=uucp   # Arch Linux
cmake -S . -B build -DDSVIEW_UDEV_GROUP=       # uaccess only
sudo usermod -aG plugdev $USER                 # then log in again
```

The AppImage carries the uaccess-only rule and, when no rule is installed,
shows the command to install it under the right name.

---

## Reliability fixes

- Captures whose length is a whole number of root nodes (2³⁰ samples, e.g. the
  longest duration in stream mode, RLE, or some U3Pro/U2Pro buffer depths) no
  longer write through a stray pointer or leak memory, on capture or when
  loading such a file.
- A logic capture that runs out of memory stops with the "Malloc Error" message
  instead of silently reading back a constant level.
- The logic snapshot initialises its capture state in its constructor.
- The CSV export no longer reads past the end of the data for logic samples
  shorter than 8 bytes, or past its channel list for analog data with more
  than 8 channels.
- A VCD export of part of a capture counts its timestamps from the start of
  the capture, as the CSV export does, instead of from 0.
- The empty path in the logo that made QtSvg warn at startup is gone.

### DSLogic and DSCope driver

- A failed firmware upload is reported and leaves the device's CPU in reset,
  instead of being taken for a success and starting a partial firmware.
- Loading the FPGA image and starting a capture give up with an error after
  2 s if the FPGA does not answer (a corrupt image, a faulty board), instead
  of hanging DSView. The image file is read in full before it is sent.
- A device whose opening fails part way is closed again. It used to stay
  claimed until DSView quit, and opening it again failed as if another program
  were using it.
- Unplugging a device during a capture no longer risks aborting DSView: the
  capture could be stopped from inside its own thread, which then waited for
  itself to end. It is now stopped from the hotplug thread. During a capture,
  the capture alone handles the USB events, so its data is no longer delivered
  from the hotplug thread now and then.
- A stopped capture ends even if the device stops answering: the transfers
  still pending are cancelled once nothing has come back for 2 s. A long
  upload after the stop is not cut short.
- In loop mode, a capture no longer waits forever for a transfer whose
  resubmission failed.
- A capture whose start fails part way cancels the transfers it had started
  instead of leaving them to complete into the next capture, and no longer
  sends DSView the end of a capture that never began.
- On Linux, a finished buffer-mode capture is read back with 4 transfers
  queued (8 at USB 3) instead of one, as on Windows, so the bus no longer
  idles between blocks.
- In stream mode, USB 2 devices queue 200 ms of transfers instead of 100 ms:
  more slack before the device overflows when DSView is busy, at the same
  display latency.
- Every register read waits 10 ms for the firmware. The environment variable
  `DSVIEW_USB_READ_DELAY_US` (0 to 100000) sets another wait, to try a
  shorter one on real hardware; opening a DSLogic takes about 40 reads. The
  waits that relied on those 10 ms now go by time (GPIF_DONE after arming a
  capture, the security block before each step of the security check), so a
  shorter wait does not fail a start or the security check on a working
  device, and no wait sends status reads back to back.
- The build warns again about functions that do not return a value
  (`-Wreturn-type` was turned off), and errors from the library's internal
  checks are no longer ignored (they were compared with `< 0`, but its error
  codes are positive).

The test suites in `DSView/tests/search`, `DSView/tests/conditions`,
`DSView/tests/snapshot` and `DSView/tests/driver` cover the search engine, the
decoder condition matcher, the logic snapshot, and the DSLogic/DSCope driver's
transfers, firmware and FPGA loading, arming, security check and opening
(against a fake libusb).

---

## Where this tree comes from

1. [DreamSourceLab/DSView](https://github.com/DreamSourceLab/DSView), the
   original.
2. [mrehkopf/DSView](https://github.com/mrehkopf/DSView), by Maximilian Rehkopf.
3. [Schildkroet/DSView](https://github.com/Schildkroet/DSView), forked from it:
   the oscilloscope tools, Qt6 port, themes, German translation, continuous
   builds and most of the new decoders come from there.
4. [lucapandolfini/DSView](https://github.com/lucapandolfini/DSView), this
   repository, re-forked from the Schildkroet fork.

Changes have since flowed between these forks in both directions. This tree
also merges [#899](https://github.com/DreamSourceLab/DSView/pull/899) (Nishanth
Menon), [#903](https://github.com/DreamSourceLab/DSView/pull/903) (Michael
Sharman) and [#908](https://github.com/DreamSourceLab/DSView/pull/908) (Huang Rui)
from DreamSourceLab/DSView, and changes by taotieren. The git history records
the author of each change.

## Building from source

On Debian or Ubuntu:

```sh
sudo apt install git gcc g++ make cmake qt6-base-dev libqt6svg6-dev libgl1-mesa-dev \
    libxkbcommon-dev libvulkan-dev libglib2.0-dev zlib1g-dev libusb-1.0-0-dev \
    libboost-dev libfftw3-dev python3-dev libudev-dev pkg-config
git clone https://github.com/lucapandolfini/DSView
cd DSView
make
sudo make install      # or: make deb, and install the package
```

[INSTALL](INSTALL) has the full list of dependencies for other distributions,
the CMake commands, and the `make deb` / `make uninstall` details.

On macOS, [macos/build-app.sh](macos/build-app.sh) builds `DSView.app` and a
disk image from Homebrew's packages, as the `macos` CI job does:

```sh
brew install cmake pkgconf qtbase qtsvg qttools glib libusb fftw boost python@3.13
macos/build-app.sh
```

The app ends up in `build-macos/stage/DSView.app` and the disk image in
`build-macos`. The script copies Qt, the other libraries and Python with its
standard library into the app, checks that nothing in it still refers to
Homebrew, and signs it ad hoc. The app needs the macOS version it was built on
or later, because Homebrew builds its libraries for that version.
[macos/smoke-test.sh](macos/smoke-test.sh) starts the app offscreen and checks
in its log that it runs from the bundle, Python loads the decoders and the demo
device opens; CI runs it with Homebrew moved away.

## Status

The DSView software is in a usable state and has official tarball releases.
However, it is still a work in progress. Some basic functionality is available
and working, but other things are always on the TODO list.

## Useful links

- [dreamsourcelab.com](https://www.dreamsourcelab.com)
- [kickstarter.com](https://www.kickstarter.com/projects/dreamsourcelab/dslogic-multifunction-instruments-for-everyone)
- [sigrok.org](https://sigrok.org)

## Copyright and license

DSView software is licensed under the terms of the GNU General Public License
(GPL), version 3 or later.

While some individual source code files are licensed under the GPLv2+, and
some files are licensed under the GPLv3+, this doesn't change the fact that
the program as a whole is licensed under the terms of the GPLv3+ (e.g. also
due to the fact that it links against GPLv3+ libraries).

Please see the individual source files for the full list of copyright holders.

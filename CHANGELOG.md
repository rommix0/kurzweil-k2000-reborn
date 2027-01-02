# Changelog

## 1.5.0

- From James Whittaker's fork, the parts under the interface, nothing visible yet: a second, silent machine that reads the
  names and data of programs, keymaps and effects over SysEx; each program parameter's place and range; editing and saving
  by SysEx with undo; MIDI learn. What they read from the OS's RAM (the chosen channel, its program, whether its editor has a
  change) is now found for all nine OS versions, not only v3.87C and v1.0C.
- A program editor, James Whittaker's: the Editor tab above the panel opens every parameter of the program that plays,
  on three pages, with knobs, menus and drawn envelopes. Changes are heard at once and can be undone, redone or reverted;
  Save, Save as and Rename write it to the K2000's memory over SysEx. A right click on a control offers MIDI learn. Its
  color can be chosen in Settings.
- James Whittaker's bar above the panel: Main, Editor and Browser pages; the program's name with next and previous, a
  favorite star, rename and Write; the channel with a list of all 16; notices when what is heard is not what is shown, which
  put it right with a click. The Browser finds programs by bank, type, favorite, name or number. Typing letters finds a
  program; the computer's digits, Enter, Esc, Backspace, Left and Right work the panel's buttons. The window is 36 pixels
  taller, and the second machine that reads the list of programs starts with it again.
- James Whittaker's two rack panels, Rack and Flat rack, next to Black and Indigo in Settings, without their names; the
  display has four colors of its own. Every panel has a level meter at the top right, quiet to loud from left to right, and its buttons are key caps that
  go down when pressed.
- Also James Whittaker's: a right click on the panel opens a menu, with MIDI learn for every button, slider, wheel and
  pedal, next to pressing two neighbours at once and holding a foot switch. Settings can put 7 8 9 on top of the number
  pad, as on a computer.
- The panel's name is a logo now, K2000 with a handwritten reborn, on all four panels. On Black and Indigo the drives
  moved up under the arrows and the Alpha Wheel, as on the racks, and their case is as tall as the racks', so without
  the keyboard the window is the same height on all four panels. The rows of buttons under the display, and the drives,
  use the room that made.
- A MIDI light under the arrow buttons blinks when MIDI comes in, from the host or a MIDI port. MIDI clock and active
  sensing, which some keyboards send all the time, leave it dark.
- Less CPU, the same sound: the sample chip reads the 16 words around a voice's place in one plain loop when none of them wraps,
  and the effects unit decodes each operation once, when the OS writes it, not 8 million times a second.
- The standalone app starts the K2000 on the screen: the VAST logo, then a trace that runs across the display for about
  two seconds, as on the K2000, at every start, change of OS and restart. Keys play once Program mode shows, about 3.5 s
  after. The OS draws the trace one pixel at a time with the display chip's bit commands, which the emulator now carries
  out. The VST3 and the Audio Unit still start ready to play, without the picture.
- The same bit commands draw the box around the KeyMap Info on the Program page, as on the K2000. The picture in the
  README shows it.
- The macOS archive runs on Intel Macs too: the app, the VST3 and the Audio Unit are universal (Apple Silicon and Intel).
- Nine OS versions run: v3.87C, v3.87J, v3.54C, v3.54J, v3.01J, v2.08J (its chips are labelled V2.0J), v2.07C, v2.07J
  and v1.0C. Settings chooses the version from a list, then the setup ROM with the buttons beside it, as before; each pair
  has its own memory. The J versions were written for the K2000's later sample chip. v3.54C and v3.54J take every setup
  ROM; v3.01J, v2.07C and v2.07J all but the 512 KB ones (v4.0, K2VX v5.00, K2000 + ROM); v2.08J only v1.2TS.
  `tools/get_roms.py` takes them from their dumps in the ROM research folder.
- The computer's arrow keys change the program, as the Alpha Wheel does: Down is the panel's plus button (the next
  program), Up its minus (the one before). They repeat when held.
- OS v3.87J runs, with every setup ROM: Settings has 3.87C and 3.87J buttons next to the setup ROMs, and each pair has a memory
  of its own. v3.87J was written for the later sample chip of the K2000; the emulator now answers it the way that chip does.
  It sounds like v3.87C. `tools/get_roms.py` takes it from `Kurzweil K2000 (v3.87J) OS Firmware ROMs.zip`.
- The LP2RES filter is 6 dB quieter. It was fitted to the manual's curve, but the recording of 21 `Passion Source` fits
  better without it, and programs of K2VX v5.00 such as 644 `Filterfunk Gtr`, 669 `Samplestar` and 700 `Ravesaw Lead`
  were much too loud (issue #9). Base programs with LP2RES change too: 21, 22, 45, 62, 82 `Perc Organ`, 93, 151 and 192.

## 1.4.0

- Random pops at the start of notes are gone. They came when a note took over a voice that had played another sound: 163
  `Orch Hit`, for example, or v3.87C's 59 `Vectoring` after other programs.
- Held buttons repeat, as on the K2000: the arrows, Chan/Bank, plus and minus start after about .4 s and go on about nine times
  a second.
- The Master page's OutA->Mix, OutB->Mix (Stereo or Mono) and OutA->FX (L+R or L Only) work. Before, they changed nothing.
- Setup ROMs v3.0 (base programs and Contemporary 800–899) and v4.0 (those and Orchestral 900–999) are recognized, each with a
  button in Settings and a memory of its own.
- Settings says when programs above 199 are silent or incomplete because RM-1 Orchestral or RM-2 Contemporary is not in the ROM
  folder.
- OS v1.0C keeps the programs 900–999 of setup ROM v1.0 when K2VX v5.00 is in the ROM folder too. It cannot read the 512 KB
  setup ROMs, and now takes one that it can.
- Wet/dry levels follow the scanner processor's own program: below about 29 % wet the effect is quieter than before, and above
  71 % the dry sound is. With OS v1.0C this changes 12 `Rockin' Lead`,
  25 `Alien Factory`, 66 `Soon`, 122 `Star Voisses` and 183 `Warm Bell`; with v3.87C and setup ROM v1.2TS 146 `Walking Bass`
  and 164 `Glassy Eyes`. A few more change when a controller moves their effect level. The difference is slight.

## 1.3.0

Three corrections of the sample chip, from the fork by leonardolopezchavira (issue #8):

- Programs with portamento play in tune, for example 99 `Modular Lead` and 70 `Lucky Lead`. When a glide reached another
  sample of the keymap, the old sample went on at the new one's speed, so notes came out at random pitches.
- Stereo samples play on both sides, for example 4 `Preview Drums`. Before, only one of the two was heard.
- The filter between the words of a sample follows the response that the fork's author measured on a K2000. The very highest
  treble is a little softer; most programs change by less than half a dB below 16 kHz.

From the same fork:

- On macOS there is also an Audio Unit, for DAWs that do not load a VST3, such as Logic Pro and GarageBand.

The releases now have an archive for macOS on Apple Silicon too, beside those for Windows and Linux.

## 1.2.1

- Setup ROM v1.2TS (the original K2000 base bank, programs 1–199 including 127 `Touch Down`) is used at the very first start
  when its pair is in the ROM folder. If v1.2TS is not there, K2VX v5.00 is used, then v1.0, then v6.0. Who already has a
  memory from version 1.2.0 stays with the setup ROM it belongs to. Each Setup keeps its own memory and factory memory, so
  switching does not mix presets or samples.
- The setup ROM "K2000 + ROM" is recognized: v1.2TS plus the programs 600–999 of K2VX v5.00, built from your own dumps with
  `tools/build_k2000_plus_rom.py` (see the guide). With v1.2TS in the folder too, K2000 + ROM is used.
- Verified the K2VX v5.00 banks with RM-1 Orchestral and RM-2 Contemporary fitted: base 1–199, VX 600–799, Contemporary
  800–899 and Orchestral 900–999 all sound.
- With K2VX v5.00 selected, K2VP presets (`K2VPBASE.KRZ`) load through Disk mode into user bank 200–398; all 199 VP
  programs were checked and sound.
- Settings has a choice of color: black, as before, or indigo, as on the K2VX. It is remembered, for the app and the plugin
  alike. From the fork by leonardolopezchavira.
- The macOS archive leaves out macOS's own file metadata, which some unzip programs left inside the app and the VST3, breaking
  their signatures. From the same fork.
- The Windows build from GitHub contains the guide.

## 1.2.0

- Settings has a button for each setup ROM of OS v3.87C in the ROM folder: K2VX v5.00, v1.0, v1.2TS and v6.0. Each has its own
  memory. The memory that version 1.1.0 or older saved for v3.87C goes to the setup ROM that version used.

From the fork by leonardolopezchavira:

- It builds on macOS 11 or later: the standalone app and the VST3 (`tools/dist-mac.sh` makes the Apple Silicon archive).
- Setup ROM v6.0 is recognized (Acoustic Piano, Stage Piano, ...).
- Samples played backwards from above their end sound; a few keys of three drum programs of setup ROM v6.0 need it.
- ROM dumps read as a larger chip, with the contents repeated or behind empty space, are recognized.
- A folder dropped on the window may hold the hidden files that macOS leaves in folders; they are passed over.

## 1.1.0

- The panel's **Keyboard** button hides the keys, sliders, wheels and pedals; the choice is remembered.
- The mouse wheel goes the way of the program list: down for the next program, up for the one before.
- Optional RM-1 Orchestral and RM-2 Contemporary sample ROMs: the four 2 MB chips of each module are recognized by
  content and played at the bank positions the OS uses (see the guide). The Setup ROM versions with the Orchestral and
  Contemporary programs (v1.0 and K2VX v5.00) are recognized too. Without the expansion chips, base programs still work
  normally; expanded layers are silent.

## 1.0.0

The first release: a standalone app and a VST3 for Windows and Linux.

- Runs the K2000's own operating system, v3.87C or v1.0C, and the firmware of its effects unit, from your ROM files. One
  version's files are enough; with both, Settings switches.
- 24 voices, all 31 algorithms, effects, sequencer, MIDI in and out, the DAW's clock.
- The front panel with its display, five octaves of keys, wheels, pressure and pedals, lettered
  like the original. The display can be light or dark.
- A level boost for the mix, up to 18 dB, that holds the peaks below full scale.
- A floppy and two SCSI drives: floppy, hard disk and CD images, and loose K2000, MIDI, WAV and AIFF files.
- 64 MB of sample RAM. Samples are saved with the DAW's project.
- Five stereo outputs: the mix, and the output pairs A to D.

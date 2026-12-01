# espkvm user guide — pairing & switching

## Zero-button setup (T-Dongle-S3 sticks flashed from the web page)

Every stick gets the same firmware and picks its own job on first boot:

1. Plug in the first stick. It looks ~5 s for an `octokey` Wi-Fi, finds
   none, and **becomes the hub** (starts the hotspot + phone web UI).
2. Plug in the next stick (any computer in range). It finds `octokey`,
   **becomes a dongle and pairs itself** — no buttons anywhere.
3. Repeat for up to 9 more.

The role is remembered across reboots. To change it, hold BOOT 5 s
(factory reset) — the stick decides again on the next boot. Plug the hub
in first; if two fresh sticks power up at the same moment, one may need a
factory reset.

An unpaired dongle keeps looking for the hub every ~20 s, so the order
you plug things in doesn't strictly matter. A dongle you "Forget" in the
web UI stays unpaired until you press its BOOT button.

## One-button pairing (Wi-Fi hubs: hub-dongle, hub-air, hub-tdeck)

Plug the new dongle into its target machine — it pairs on its own at
boot. If it was forgotten earlier, **short-press BOOT**. Nothing to press
on the hub.

The dongle scans for the hub's Wi-Fi (`octokey` by default), joins it
with the preset password (`octokey-air` by default), asks the hub to open
its pairing window (`POST /api/pair`), runs the usual encrypted pairing
handshake and then leaves the Wi-Fi again. It takes a few seconds; the
LED blinks fast / the LCD says `PAIRING` meanwhile, then goes solid.

- The dongle's `ESPKVM_HUB_SSID` / `ESPKVM_HUB_PASSWORD` (menuconfig →
  espkvm dongle) must match the hub's `ESPKVM_AP_SSID` /
  `ESPKVM_AP_PASSWORD`. If you change the hub's password, rebuild the
  dongles with the same one.
- The dongle learns the hub's channel during pairing, so the two no longer
  have to be built with the same `ESPKVM_CHANNEL`.
- If the Wi-Fi isn't found (e.g. an encoder hub with no Wi-Fi network),
  the dongle falls back to the manual flow below for 15 s.

## Pairing a dongle (manual)

1. **Hub:** hold the encoder button for **3 seconds** → the OLED shows
   `PAIRING MODE`. The window stays open for 30 s (click to cancel).
2. **Dongle:** plug it into the target machine, then **short-press the
   BOOT button** (the button marked `0` on the S2 Mini). Its LED switches
   to a fast blink while it talks to the hub.
3. Within a second the hub shows `Paired PC n` and the dongle LED goes
   **solid**. The dongle is assigned the lowest free slot (0–9) and both
   sides remember each other permanently (survives power loss).

Re-pairing an already-known dongle (e.g. after re-flashing the hub… or
just for fun) keeps its slot number and display name.

During pairing the two devices perform an ephemeral Diffie–Hellman
exchange and derive a fresh per-dongle encryption key — nothing secret
travels over the air. Details in [SECURITY.md](SECURITY.md).

**On espkvm Air** (phone-controlled hub, no physical keyboard): open the
**Devices** tab in the phone web app and tap **"+ Pair a new dongle"**
instead of holding an encoder — everything else (BOOT press, 30 s window,
slot assignment) is identical. See [BUILD.md](BUILD.md#espkvm-air-phone-as-the-hub-no-usb-keyboard).

**On the T-Deck hub** (onboard keyboard/trackball, no phone/PC): hold the
trackball's center button for 3 s instead of an encoder — same 30 s
window, same BOOT-press-on-the-dongle step.

## Switching machines

**Encoder:** rotate to move the cursor across paired slots (the bottom
strip shows all ten), click to switch. The OLED shows the active slot's
number, name and link status.

**Hotkey, from the keyboard itself:** double-tap **Right-Ctrl**, then press
a digit — `3` jumps to slot 3, `0` to slot 0. `Esc` cancels; so does doing
nothing for 2 s. The header bar inverts while espkvm is waiting for the
digit. The chord is intercepted at the hub and **never reaches the target
machine**; the timing windows are tunable in `menuconfig`.

**On espkvm Air:** tap any slot in the **Devices** tab to switch — that's
the whole gesture, no hotkey needed since the phone screen is always
right there.

**On the T-Deck hub:** double-tap the **Alt** key (its keyboard has no
Right-Ctrl), then a digit. Alt is otherwise sent to the target machine as
Ctrl — see [BUILD.md](BUILD.md#espkvm-hub-tdeck-fully-self-contained-no-phonepc-needed)
for the full key-remap table this board needs.

On every switch the hub sends a *release-all* to the machine you're
leaving, so a key held during the switch can't stay stuck there. The
dongles also release everything on their own if the hub goes silent for
1.5 s while something is held — yanking the hub's power mid-keypress is
handled.

If the hub reboots it comes back on the last active slot.

## Dongle LCD (LILYGO T-Dongle-S3)

Dongles with the T-Dongle-S3's screen show their **slot number as a huge
digit**, so you always know which digit to press after the Right-Ctrl
double-tap. The screen turns **green with "ACTIVE"** on whichever machine
is currently selected, and warns with `hub offline` / `USB not up` when
something's wrong. S2 Mini dongles convey the same states with their LED
(see below).

## Flashing a brand-new dongle — no PC needed

The hub can install the dongle firmware itself:

1. Unplug the keyboard from the hub.
2. Hold the dongle's **BOOT** button and plug it into the hub's USB port
   (this puts it in bootloader mode).
3. Wait ~30 s. Display hubs show "DONGLE FLASH"; the headless hub sweeps
   its LED row back and forth. All-LEDs-solid / "flashed" = done, the
   dongle reboots into espkvm firmware.
4. Unplug it, plug the keyboard back, and pair as usual.

(The hub keeps a copy of the dongle firmware in its own flash; the web
flasher installs it alongside the hub firmware automatically. If you see
"dimage partition empty" in the hub log, flash the pack once:
`esptool.py write_flash 0x290000 espkvm-dongle-pack.bin`.)

## Link status

The bottom strip on the OLED shows one cell per slot: `-` = empty,
digit = paired, inverted digit = active. A dot above a digit means that
dongle is currently **offline** (machine off, out of range...). Status
comes from real radio ACKs, refreshed every 0.5 s for the active slot and
every 2 s for the rest. Input to an offline machine is dropped, never
queued — when the machine comes back you won't get a burst of stale
keystrokes.

## Forgetting a dongle

Double-click the encoder → menu → rotate to `Forget <name>` → click.
The hub tells the dongle to factory-reset itself (if it's in range) and
deletes the slot either way.

## Factory reset

- **Dongle:** hold BOOT for 5 s → wipes its pairing, reboots unpaired
  (slow LED blink).
- **Hub:** `idf.py erase-flash` (wipes pairings, keys and the boot
  counter).

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| Dongle LED blinks slowly, hub says nothing | Not paired: hub into pairing mode first, then press BOOT |
| `no kbd!` on the OLED | The hub doesn't see your keyboard — check the USB-A breakout wiring and that 5 V is actually present |
| Typing lands on the wrong machine | Look at the inverted digit on the strip — you probably switched with the hotkey without noticing |
| Slot shows offline but the PC is on | USB port may have powered down the dongle; try another port or disable USB selective suspend |
| Pairing times out | Both sides must be on the same Wi-Fi channel (`menuconfig → espkvm`, default 1); rebuild if you changed it on only one side |
| Media keys do nothing | Some keyboards send vendor-specific usages; open an issue with the descriptor dump from the hub's log |

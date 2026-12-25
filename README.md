# Living Atlas 2.0 · One Life, Then Another

[简体中文](https://github.com/andyclm/wanxiang-sandbox/tree/main) · [Community edition](https://ai-passport.folotoy.com/plays/304/) · [Controls](#controls) · [Browser build](#play-on-a-computer) · [Firmware](#build-the-firmware)

Pick a village by the river and remember the color of its flag. Let a century pass. The river may have shifted, the village may have walls, and another flag may be flying over the gate. Zoom in and meet someone who lives there.

Living Atlas is an offline pixel sandbox for the FoloToy AI Passport. Leave the world running on your desk or slow it down to follow one villager through a lifetime.

<p align="center">
  <img src="assets/guide/01-century.png" width="46%" alt="The same world at the beginning and a century later">
  <img src="assets/guide/02-day-night.png" width="46%" alt="City walls by day and harbor lights by night">
</p>

## From a continent to a family

- **Watch the world grow.** Seasons turn, herds graze and wolves hunt. Villagers cut timber, build homes and tend fields. Settlements grow into fortified towns and industrial cities. Merchant ships brave pirates while armies gather, lay siege and retreat.
- **Follow a life.** On the map, press OK and choose Follow a Life. Pick someone from six families. A gold arrow marks your villager as they grow up, make a living and start a family. Press OK to open Life Story, look back at a parent or follow an heir.
- **Change the landscape.** Bring rain, plant a forest, wake a volcano, start a flood or wildfire, or found a new realm. Use Up and Down to choose a location and OK to confirm each step. Open Then & Now to compare the landscape with its original state.
- **Read the news.** Find a past event on the map through History. Check World News for trade and discoveries or open Kingdoms to see how the realms are faring.

<p align="center">
  <img src="assets/guide/03-life-story.png" width="46%" alt="Kai's life story from logger to king">
  <img src="assets/guide/04-next-generation.png" width="46%" alt="Following Kai's daughter Lia">
</p>

These illustrations use frames from one playthrough. Kai cuts timber at sixteen and founds a kingdom at forty-six. Follow his daughter Lia and you’re back by the river, where she’s tending her fields by moonlight.

## Controls

Both Standard and Motion editions use the same three buttons. No motion input, controller or Wi-Fi is required. Hold a button for about half a second.

| Button | Map | Following someone | Hold |
| --- | --- | --- | --- |
| Up | Cycle map views | Return to the map | Pause or resume |
| Down | Change speed | Change speed | Hide or show the interface |
| OK | Open the menu | View a biography | Save on the map or go back in a menu |

In menus, use Up and Down to browse and OK to choose. The device saves roughly every two minutes. Hold OK on the map before switching off. Confirming New World replaces your current world. Browser and device saves are separate.

This branch defaults to English. When the interface is hidden, the sea extends to the edges of the screen. Close-ups and follow mode show the scenery behind the top and bottom bars.

## Play on a computer

Run these commands at the repository root with Python 3.11. The browser build compiles the same simulation and renderer to WebAssembly.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install ziglang==0.14.1
python tools/tide_preview.py
deactivate
```

Open `build/Living-Atlas-2.0.html` in a browser. Use ↑, ↓ and Enter or the on-screen buttons. Enable local storage to resume your world later. Once built, the page works offline.

## Build the firmware

The target is an ESP32-C3 with 8 MB of flash. Install and activate ESP-IDF 5.5.3. Use Bash, Python 3 and a C11 compiler. The first firmware build downloads the pinned components. The font tables are included.

```sh
./tools/validate.sh --static     # Check glyphs and run game tests on the host
./tools/validate.sh --firmware   # Compile, merge and verify the partition layout
```

Run `./tools/validate.sh` to do both. The script builds and verifies files without flashing a device.

**Protect your saves.** The merged image `build/FoloToy-AI-Passport-full.bin` starts at `0x0` and overwrites the save area. To upgrade an existing world, back up your data and verify that the device matches [partitions.csv](partitions.csv). Write only the application image `build/FoloToy-AI-Passport.bin` at `0x10000`. Never write the application image at `0x0`.

## Source and licenses

| Path | Contents |
| --- | --- |
| [main](main) | Terrain, kingdoms, families, wildlife, rendering and saves |
| [components/bsp](components/bsp) | Board support |
| [tests](tests) | Simulation, succession, wildlife, save and rendering tests |
| [tools](tools) | Build checks, font validation and browser build tools |

Based on [FoloToy/ai-passport](https://github.com/FoloToy/ai-passport/tree/c4072edd0be930b39f6d6c1e72c75012ee4c5a8a). The code retains the upstream copyright notice and is distributed under the [MIT license](LICENSE). The Noto Sans SC font subset is covered by the [SIL Open Font License 1.1](assets/fonts/OFL.txt). External dependencies retain their own licenses.

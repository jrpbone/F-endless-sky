# Ship Builder

An app to design ships for [Endless Sky](https://endless-sky.github.io) and export them as a plugin `.zip`. It runs on Android and Windows, works without internet, and is not part of the game.

- **Look:** draw your own hull and wings with your finger, put detailed parts on them, and resize and turn everything by hand. A small game screen below the size slider shows how big the ship will be in the game. Or use your own picture from above, or the look of a ship from the game
- **Deck:** draw rooms on a grid, with doors, stairs, ladders and up to five floors, and choose walls, floor and light for every room
- **Ship and outfits:** set every number, choose from all outfits of the game, or make your own
- **Where:** a free gift, shipyards of your choice, a start for new pilots, and which factions fly it
- **Finish:** build the deck, walk through it, and export the `.zip`

## Get it

Open the latest **Ship Builder** run in the Actions tab and download `ShipBuilder-Android` or `ShipBuilder-Windows`. The Windows app uses Microsoft Edge, which is part of Windows.

## Use the .zip

- **Android:** in the game, open Preferences, then Plugins, and press Import
- **Windows:** put the `.zip` into the plugins folder of the game

Start the game again afterwards. Walking inside your ship needs a version of the [Boarding Battles fork](https://github.com/jrpbone/F-endless-mobile) that reads decks from plugins. In every other version the ship flies and fights, just without rooms.

## Files

- `web`: the pages, the same in both apps. `web/builder/py` holds [Pyodide](https://github.com/pyodide/pyodide) 314.0.8 (MPL 2.0, with Python under the PSF license) and [NumPy](https://github.com/numpy/numpy) 2.6.0 (BSD 3-Clause)
- `engine`: how `deck.py` and `bake.wasm` in `web/builder` were made
- `android`, `windows`: the two small apps around the pages

Code: GNU GPL, version 3 or later, like the game. Pictures of ships, outfits and walls come from the game and keep their own licenses, listed in its `copyright` file.

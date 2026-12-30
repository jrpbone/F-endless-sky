# Ship builder sources

The ship builder is in `android/app/src/main/assets/battle/builder.html` and the folder `builder` next to it. It runs without internet on Android and Windows.

- `builder/*.js` are the screens and can be edited directly
- `builder/deck.py` furnishes the rooms and builds the walls. `layout.py`, `cut.py` and `assemble.py` are the parts it is made of
- `bake.c` computes the light. `builder/bake.wasm` was made with `zig cc -target wasm32-wasi -O3 -msimd128 -ffast-math -mexec-model=reactor`
- `data.py` collects outfits, ships, planets and factions from the `data` folder. Run it again after the game data changes
- `builder/py` holds [Pyodide](https://github.com/pyodide/pyodide) 314.0.8 (MPL 2.0, with Python under the PSF license) and [NumPy](https://github.com/numpy/numpy) 2.6.0 (BSD 3-Clause), both unchanged except that NumPy comes without its tests

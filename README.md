# Room Viewer

A macOS app for browsing Wimpy rooms and GGPack archives from *Thimbleweed Park* and *Delores*. Built with Qt 6 Widgets and a Rust resource reader.

![Room Viewer displaying the hotel lobby from a Thimbleweed Park GGPack](docs/images/room-viewer.png)

*Thimbleweed Park hotel lobby, loaded directly from GGPack. Game artwork belongs to its respective owners.*

## What you can do

- Browse rooms, inspect layers and toggle individual sprites.
- Adjust layer position, size and opacity for the current session.
- Pan, zoom and frame a shot with presets or custom dimensions.
- Export PNGs with transparency, without the frame or interface controls.

Source files stay unchanged. Rooms are static previews; scripts, actors, lighting and game effects are not simulated.

## Build & run

Requires macOS, CMake, Rust/Cargo and Qt 6. Keep the `nscumm` and `bonates-qt-style` checkouts alongside this repository:

```text
parent/
├── room-viewer/
├── nscumm/
└── bonates-qt-style/
```

With Qt installed through Homebrew:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build -j4
open build/RoomViewer.app
```

The development app uses your local Qt installation. Supply your own game files; game archives are not included.

## Use

Open a numbered `.ggpack` archive or a `.wimpy` file with **⌘O**, then select a room. Loose Wimpy files need their companion atlases and images in the project folders.

Drag the capture frame to compose a shot. Use trackpad gestures to pan and zoom; hold **⌘** to transform the entire canvas. Press **⌘0** to fit the room and **⌘S** to save a PNG. The app remembers your capture folder.

For a centered 320 × 180 export from the command line:

```sh
build/RoomViewer.app/Contents/MacOS/RoomViewer \
  --open /path/to/ThimbleweedPark.ggpack1 \
  --room HotelLobby.wimpy \
  --export /tmp/hotel-lobby.png
```

Add `--hide-layer Background` to omit a layer by name.

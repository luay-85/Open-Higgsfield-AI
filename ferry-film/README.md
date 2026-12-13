# The Last Ferry

A 12-second C++ film (1280×720, 24 fps, stereo). Based on technique #503 "Wet streets at night"
from github.com/petergpt/cpp-3d-styles (MIT): a mirror camera below the ground renders the world
upside down, and the wet pier samples it through the water's slope, smeared vertically by roughness.

The last ferry has just left. Its lights recede in a puddle on the pier and slip behind the breakwater.
A bicycle wheel coasts in and stops. Hold. The lights come back, bow on: red and green together.

## Build

Needs clang++ (C++20), FFmpeg with libx264, Python 3 with NumPy.

    ./preview.sh 24,150,270 1280         # PNG proofs in proofs/
    ./render.sh build/picture.mp4 1280   # picture only, 4 parallel chunks
    python3 src/sound.py build/sound.wav # soundtrack
    ffmpeg -i build/picture.mp4 -i build/sound.wav -map 0:v -map 1:a -c:v copy -c:a aac -b:a 192k the-last-ferry.mp4

## Where to change things (src/ferry.cpp)

- Story timing: `tIn`, `tStop`, `xStop`, `xStart` (wheel); `ferry()` holds both ferry paths and lights.
- Camera: `eyeY` (9 cm above the pier), `horiz`, `lens`, `focusZ`.
- Puddle shape and wetness: `buildGround()`; ripples and wake: `ripples()`, `buildWakes()`.
- Wheel, spokes, fork: `drawWheel()`; grade, bloom and depth of field: `print()`.
- Sound uses the same clock: edit the matching constants in `src/sound.py`.

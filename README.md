# auto-scale-factor

Loads a `.slint` file with the Slint C++ interpreter and shows it fullscreen on a Wayland
compositor (such as weston), with a scale factor chosen so that one logical pixel measures
**0.313 mm** on the screen.

Weston reports a scale factor of 1 unless it is configured otherwise. Before the UI is shown,
this program connects to the compositor, reads the physical size (mm) and the current mode (px)
of the output from `wl_output`, and computes:

    mm_per_px    = average(physical_width_mm / mode_width_px, physical_height_mm / mode_height_px)
    scale_factor = 0.313 / mm_per_px

The compositor's physical size comes from the EDID's basic display parameters, in whole
centimeters. When the program can read the output's EDID from `/sys/class/drm/card*-<output>/edid`,
it uses the millimeter size of the detailed timing descriptor for the current mode instead.

It sets the result as `SLINT_SCALE_FACTOR`, which Slint's winit backend and the interpreter read
once, before the first window is created. If `SLINT_SCALE_FACTOR` is already set, it is left alone.

## Build

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
    cmake --build build

## Run

    ./build/auto-scale-factor examples/responsive-with-breakpoints.slint
    ./build/auto-scale-factor --output HDMI-A-1 examples/responsive-with-breakpoints.slint

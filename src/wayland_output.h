#pragma once

#include <string>
#include <vector>

/// What a compositor reports about one wl_output.
struct OutputInfo
{
    std::string name; // from wl_output.name (version 4+), may be empty
    std::string make;
    std::string model;
    int physical_width_mm = 0;
    int physical_height_mm = 0;
    int mode_width_px = 0; // current mode, in hardware pixels
    int mode_height_px = 0;
    int compositor_scale = 1; // wl_output.scale (version 2+)

    /// Millimeters per hardware pixel, averaged over both axes where both are known.
    /// Returns 0 when the compositor did not report a usable physical size.
    double mm_per_px() const;
};

/// Connects to the Wayland display named by WAYLAND_DISPLAY, collects the outputs the
/// compositor announces and disconnects again. Returns an empty list when no Wayland
/// display can be reached.
std::vector<OutputInfo> query_wayland_outputs();

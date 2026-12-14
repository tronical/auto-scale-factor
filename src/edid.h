#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

struct SizeMm
{
    int width = 0;
    int height = 0;
};

/// Returns the image size, in millimeters, that the EDID's detailed timing descriptor for a
/// width_px x height_px mode states. The EDID's basic display parameters, which the kernel
/// passes on to the compositor, only state the size in whole centimeters, and some displays
/// get them wrong; the detailed timing descriptors state it in millimeters.
std::optional<SizeMm> edid_size_for_mode(std::span<const uint8_t> edid, int width_px,
                                         int height_px);

/// Reads the EDID of the DRM connector named `connector` (such as "HDMI-A-1", which is also
/// the name weston gives the output) from /sys/class/drm and looks up the size for the mode
/// with edid_size_for_mode().
std::optional<SizeMm> drm_connector_size_for_mode(std::string_view connector, int width_px,
                                                  int height_px);

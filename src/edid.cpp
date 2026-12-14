#include "edid.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

constexpr size_t BLOCK_SIZE = 128;
constexpr size_t DESCRIPTOR_SIZE = 18;
constexpr uint8_t CTA_EXTENSION_TAG = 0x02;

/// Decodes one 18-byte descriptor. Returns its size if it is a (non-interlaced) detailed
/// timing descriptor for the given mode that states a size.
std::optional<SizeMm> match_detailed_timing(std::span<const uint8_t, DESCRIPTOR_SIZE> d,
                                            int width_px, int height_px)
{
    bool is_timing = d[0] != 0 || d[1] != 0; // other descriptors have a zero pixel clock
    bool interlaced = d[17] & 0x80; // then the vertical size counts one field
    if (!is_timing || interlaced)
        return {};

    int h_active = d[2] | ((d[4] & 0xf0) << 4);
    int v_active = d[5] | ((d[7] & 0xf0) << 4);
    int width_mm = d[12] | ((d[14] & 0xf0) << 4);
    int height_mm = d[13] | ((d[14] & 0x0f) << 8);

    if (h_active != width_px || v_active != height_px || width_mm == 0 || height_mm == 0)
        return {};
    return SizeMm { width_mm, height_mm };
}

} // namespace

std::optional<SizeMm> edid_size_for_mode(std::span<const uint8_t> edid, int width_px,
                                         int height_px)
{
    static constexpr uint8_t header[] = { 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00 };
    if (edid.size() < BLOCK_SIZE || !std::equal(std::begin(header), std::end(header), edid.begin()))
        return {};

    // The base block has four descriptors at fixed offsets.
    for (size_t offset = 54; offset + DESCRIPTOR_SIZE <= 126; offset += DESCRIPTOR_SIZE) {
        if (auto size = match_detailed_timing(edid.subspan(offset).first<DESCRIPTOR_SIZE>(),
                                              width_px, height_px))
            return size;
    }

    // CTA-861 extension blocks list further detailed timings, starting at the offset in byte 2.
    for (size_t block = BLOCK_SIZE; block + BLOCK_SIZE <= edid.size(); block += BLOCK_SIZE) {
        auto ext = edid.subspan(block, BLOCK_SIZE);
        if (ext[0] != CTA_EXTENSION_TAG || ext[2] < 4)
            continue;
        for (size_t offset = ext[2]; offset + DESCRIPTOR_SIZE < BLOCK_SIZE; offset += DESCRIPTOR_SIZE) {
            if (auto size = match_detailed_timing(ext.subspan(offset).first<DESCRIPTOR_SIZE>(),
                                                  width_px, height_px))
                return size;
        }
    }
    return {};
}

std::optional<SizeMm> drm_connector_size_for_mode(std::string_view connector, int width_px,
                                                  int height_px)
{
    if (connector.empty())
        return {};

    // The connector directories are named card<N>-<connector>.
    std::error_code ec;
    const std::string suffix = "-" + std::string(connector);
    for (const auto &entry : std::filesystem::directory_iterator("/sys/class/drm", ec)) {
        std::string name = entry.path().filename().string();
        if (!name.starts_with("card") || !name.ends_with(suffix))
            continue;

        // sysfs reports a size of 0 for the file: read it to the end instead.
        std::ifstream file(entry.path() / "edid", std::ios::binary);
        std::vector<uint8_t> edid { std::istreambuf_iterator<char>(file),
                                    std::istreambuf_iterator<char>() };
        if (auto size = edid_size_for_mode(edid, width_px, height_px))
            return size;
    }
    return {};
}

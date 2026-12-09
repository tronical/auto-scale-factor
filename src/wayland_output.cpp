#include "wayland_output.h"

#include <wayland-client.h>

#include <algorithm>
#include <cstring>
#include <memory>

double OutputInfo::mm_per_px() const
{
    double sum = 0;
    int axes = 0;
    if (physical_width_mm > 0 && mode_width_px > 0) {
        sum += double(physical_width_mm) / mode_width_px;
        ++axes;
    }
    if (physical_height_mm > 0 && mode_height_px > 0) {
        sum += double(physical_height_mm) / mode_height_px;
        ++axes;
    }
    return axes ? sum / axes : 0.;
}

namespace {

struct Output
{
    wl_output *proxy = nullptr;
    OutputInfo info;
};

struct State
{
    std::vector<std::unique_ptr<Output>> outputs;
};

void output_geometry(void *data, wl_output *, int32_t, int32_t, int32_t physical_width,
                     int32_t physical_height, int32_t, const char *make, const char *model, int32_t)
{
    auto *out = static_cast<Output *>(data);
    out->info.physical_width_mm = physical_width;
    out->info.physical_height_mm = physical_height;
    out->info.make = make ? make : "";
    out->info.model = model ? model : "";
}

void output_mode(void *data, wl_output *, uint32_t flags, int32_t width, int32_t height, int32_t)
{
    if (!(flags & WL_OUTPUT_MODE_CURRENT))
        return;
    auto *out = static_cast<Output *>(data);
    out->info.mode_width_px = width;
    out->info.mode_height_px = height;
}

void output_done(void *, wl_output *) { }

void output_scale(void *data, wl_output *, int32_t factor)
{
    static_cast<Output *>(data)->info.compositor_scale = factor;
}

void output_name(void *data, wl_output *, const char *name)
{
    static_cast<Output *>(data)->info.name = name ? name : "";
}

void output_description(void *, wl_output *, const char *) { }

const wl_output_listener output_listener = {
    .geometry = output_geometry,
    .mode = output_mode,
    .done = output_done,
    .scale = output_scale,
    .name = output_name,
    .description = output_description,
};

void registry_global(void *data, wl_registry *registry, uint32_t id, const char *interface,
                     uint32_t version)
{
    if (std::strcmp(interface, wl_output_interface.name) != 0)
        return;
    auto *state = static_cast<State *>(data);
    // Version 4 adds the name event; don't ask for more than this client knows about.
    uint32_t bind_version = std::min<uint32_t>(version, 4);
    auto out = std::make_unique<Output>();
    out->proxy = static_cast<wl_output *>(
            wl_registry_bind(registry, id, &wl_output_interface, bind_version));
    wl_output_add_listener(out->proxy, &output_listener, out.get());
    state->outputs.push_back(std::move(out));
}

void registry_global_remove(void *, wl_registry *, uint32_t) { }

const wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

} // namespace

std::vector<OutputInfo> query_wayland_outputs()
{
    wl_display *display = wl_display_connect(nullptr);
    if (!display)
        return {};

    State state;
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registry_listener, &state);
    // First round trip: receive the globals and bind the outputs.
    // Second round trip: receive the events the outputs send once bound.
    wl_display_roundtrip(display);
    wl_display_roundtrip(display);

    std::vector<OutputInfo> result;
    for (auto &out : state.outputs) {
        result.push_back(out->info);
        if (wl_output_get_version(out->proxy) >= WL_OUTPUT_RELEASE_SINCE_VERSION)
            wl_output_release(out->proxy);
        else
            wl_output_destroy(out->proxy);
    }
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    return result;
}

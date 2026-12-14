// Loads a .slint file with the Slint interpreter and shows it fullscreen, with a scale factor
// chosen so that one logical pixel measures TARGET_MM_PER_PX on the screen.

#include "edid.h"
#include "wayland_output.h"

#include <slint-interpreter.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {

/// The physical size, in millimeters, that one logical pixel should have.
constexpr double TARGET_MM_PER_PX = 0.313;

void print_usage(const char *argv0)
{
    std::fprintf(stderr,
                 "Usage: %s [--output NAME] FILE.slint\n"
                 "\n"
                 "  --output NAME  compute the scale factor for the Wayland output NAME\n"
                 "                 (default: the first output that reports a physical size)\n"
                 "\n"
                 "If SLINT_SCALE_FACTOR is already set, it is left untouched.\n",
                 argv0);
}

/// Picks the output to scale for and sets SLINT_SCALE_FACTOR so that one logical pixel is
/// TARGET_MM_PER_PX millimeters on it. Must run before Slint creates its first window: the
/// winit backend reads the variable once.
void apply_scale_factor(std::string_view wanted_output)
{
    if (const char *preset = std::getenv("SLINT_SCALE_FACTOR")) {
        std::fprintf(stderr, "SLINT_SCALE_FACTOR is already set to %s, keeping it\n", preset);
        return;
    }

    auto outputs = query_wayland_outputs();
    if (outputs.empty()) {
        std::fprintf(stderr, "No Wayland outputs found; not overriding the scale factor\n");
        return;
    }

    const OutputInfo *chosen = nullptr;
    for (auto &out : outputs) {
        std::fprintf(stderr, "Output '%s' (%s %s): %dx%d px, %dx%d mm, compositor scale %d\n",
                     out.name.c_str(), out.make.c_str(), out.model.c_str(), out.mode_width_px,
                     out.mode_height_px, out.physical_width_mm, out.physical_height_mm,
                     out.compositor_scale);

        // The compositor only knows the size in whole centimeters, from the EDID's basic display
        // parameters. Prefer the millimeters of the EDID's detailed timing for the current mode.
        if (auto edid_size = drm_connector_size_for_mode(out.name, out.mode_width_px,
                                                         out.mode_height_px)) {
            std::fprintf(stderr, "  EDID detailed timing for %dx%d: %dx%d mm, using that instead\n",
                         out.mode_width_px, out.mode_height_px, edid_size->width, edid_size->height);
            out.physical_width_mm = edid_size->width;
            out.physical_height_mm = edid_size->height;
        }

        if (chosen)
            continue;
        if (wanted_output.empty() ? out.mm_per_px() > 0 : out.name == wanted_output)
            chosen = &out;
    }

    if (!chosen) {
        if (wanted_output.empty())
            std::fprintf(stderr, "No output reports a physical size; not overriding the scale factor\n");
        else
            std::fprintf(stderr, "No output named '%.*s'; not overriding the scale factor\n",
                         int(wanted_output.size()), wanted_output.data());
        return;
    }

    double mm_per_px = chosen->mm_per_px();
    if (mm_per_px <= 0) {
        std::fprintf(stderr, "Output '%s' reports no physical size; not overriding the scale factor\n",
                     chosen->name.c_str());
        return;
    }

    double scale_factor = TARGET_MM_PER_PX / mm_per_px;
    std::fprintf(stderr, "Using output '%s': %.4f mm/px, scale factor %.4f for %.3f mm per logical px\n",
                 chosen->name.c_str(), mm_per_px, scale_factor, TARGET_MM_PER_PX);

    char value[32];
    std::snprintf(value, sizeof(value), "%.4f", scale_factor);
    setenv("SLINT_SCALE_FACTOR", value, 1);
}

} // namespace

int main(int argc, char **argv)
{
    std::string_view output_name;
    const char *path = nullptr;

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--output" && i + 1 < argc) {
            output_name = argv[++i];
        } else if (arg == "-h" || arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (!path && !arg.starts_with("-")) {
            path = argv[i];
        } else {
            print_usage(argv[0]);
            return 1;
        }
    }
    if (!path) {
        print_usage(argv[0]);
        return 1;
    }

    apply_scale_factor(output_name);

    slint::interpreter::ComponentCompiler compiler;
    auto definition = compiler.build_from_path(path);

    for (const auto &diag : compiler.diagnostics()) {
        using slint::interpreter::DiagnosticLevel;
        bool is_problem = diag.level == DiagnosticLevel::Error || diag.level == DiagnosticLevel::Warning;
        // Skip remarks that aren't about the file, such as the one about the language edition.
        if (!is_problem && diag.source_file.empty())
            continue;
        const char *level = diag.level == DiagnosticLevel::Error ? "error"
                : diag.level == DiagnosticLevel::Warning         ? "warning"
                : diag.level == DiagnosticLevel::Info            ? "info"
                                                                 : "note";
        std::string_view file = diag.source_file, message = diag.message;
        std::fprintf(stderr, "%.*s:%zu:%zu: %s: %.*s\n", int(file.size()), file.data(),
                     size_t(diag.line), size_t(diag.column), level, int(message.size()),
                     message.data());
    }

    if (!definition) {
        std::fprintf(stderr, "Could not load %s\n", path);
        return 1;
    }

    auto instance = definition->create();
    instance->window().set_fullscreen(true);

    // A fullscreen window has no decorations to close it with: if the root component declares
    // `callback quit();`, calling it from the UI ends the program.
    if (instance->set_callback("quit", [](std::span<const slint::interpreter::Value>) {
            slint::quit_event_loop();
            return slint::interpreter::Value();
        }))
        std::fprintf(stderr, "The UI can quit through its 'quit' callback\n");

    // Report the size the compositor gave the fullscreen window, once it has settled.
    slint::Timer::single_shot(std::chrono::milliseconds(500), [weak = slint::ComponentWeakHandle(instance)] {
        auto instance = weak.lock();
        if (!instance)
            return;
        const auto &window = (*instance)->window();
        auto physical = window.size();
        float scale = window.scale_factor();
        std::fprintf(stderr, "Window: %ux%u physical px, %.1fx%.1f logical px at scale factor %.4f\n",
                     physical.width, physical.height, physical.width / scale,
                     physical.height / scale, scale);
    });

    instance->run();
    return 0;
}

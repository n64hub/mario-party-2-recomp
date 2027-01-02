// The settings: RecompFrontend's General, Controls, Graphics, Sound and Mods tabs, with its default bindings. Its own
// Graphics options carry what a recomp needs: Resolution and MS Anti-Aliasing (high resolution), Framerate
// (interpolation to the display's rate) and Aspect Ratio and HUD Placement (widescreen). The General tab ends with the
// board's options, Board Movement and Map Scrolling, which lib/mario-party-engine's src/board_options.cpp words and
// us.toml hooks, then Character Models and Message Box Text (src/character_models.cpp and src/window_text.cpp in the
// engine; patches/window_text.c hides the text). The Graphics tab ends with the game's See-Through Models,
// whether faded models and Crane Game's beam are drawn without their seams' lines (src/game/faded_models.cpp,
// src/game/crane_game_wash.cpp), and 2D Backgrounds, whether a 2D picture of the screen's size behind a menu, a board's
// opening or a results screen is zoomed to a wide window's sides (patches/background.c's zoom_to_fill), then Input Lag
// (src/input_lag.cpp in the engine) and Background Colors (src/background_colors.cpp in the engine).

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

#include "recomp.h"
#include "recompui/config.h"
#include "recompui/renderer.h"
#include "util/file.h"
#include "../../lib/mario-party-engine/src/board_options.h"
#include "../../lib/mario-party-engine/src/character_models.h"
#include "../../lib/mario-party-engine/src/input_lag.h"
#include "../../lib/mario-party-engine/src/background_colors.h"
#include "../../lib/mario-party-engine/src/default_controls.h"
#include "../../lib/mario-party-engine/src/fast_forward.h"
#include "../../lib/mario-party-engine/src/rewind.h"
#include "../../lib/mario-party-engine/src/match_settings.h"
#include "../../lib/mario-party-engine/src/texture_filter.h"
#include "../../lib/mario-party-engine/src/window_text.h"
#include "marioparty2.h"

namespace {
    enum class SeeThroughModels {
        Smooth,
        Original,
        OptionCount
    };
    const std::vector<recomp::config::ConfigOptionEnumOption> see_through_models_options = {
        {SeeThroughModels::Smooth, "Smooth", "Smooth"},
        {SeeThroughModels::Original, "Original", "Original"},
    };
    const std::string see_through_models_option = "see_through_models";
    // Read by the game's thread for each part it draws, so kept here rather than looked up each time. A first start has
    // no graphics.json and calls no callback: the default stands.
    std::atomic<bool> see_through_smooth{true};
}

// 1 when See-Through Models is Smooth (src/game/faded_models.cpp, src/game/crane_game_wash.cpp).
extern "C" int mp2_see_through_smooth(void) {
    return see_through_smooth.load(std::memory_order_relaxed);
}

enum class BgZoom2D : uint32_t {
    Original,
    Zoom,
};

static const std::string bg_zoom_2d_option = "bg_zoom_2d";
static const std::vector<recomp::config::ConfigOptionEnumOption> bg_zoom_2d_options = {
    { BgZoom2D::Original, "Original", "Original (4:3)" },
    { BgZoom2D::Zoom, "Zoom", "Zoom to Fill" },
};
// Read by the game's thread each frame, as see_through_smooth is.
static std::atomic<BgZoom2D> bg_zoom_2d{BgZoom2D::Zoom};

// The native patches/background.c and patches/widescreen.c call: 1 when 2D Backgrounds is Zoom to Fill, the host's in
// an online match, as the zoom writes game memory (src/game/netplay.cpp).
extern "C" void recomp_bg_zoom_2d(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    uint32_t mode = mp_match_setting(bg_zoom_2d_option, uint32_t(bg_zoom_2d.load(std::memory_order_relaxed)));
    ctx->r2 = mode == uint32_t(BgZoom2D::Zoom) ? 1 : 0;
}

// The native patches/sea_filter.c calls: 1 when Texture Filtering is Original (the N64's 3-point filter).
extern "C" void recomp_texture_filter_original(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    auto value = recompui::config::get_graphics_config().get_option_value(recompui::config::graphics::options::tf_option);
    ctx->r2 = (static_cast<recompui::renderer::TextureFilter>(std::get<uint32_t>(value)) ==
               recompui::renderer::TextureFilter::Original) ? 1 : 0;
}

// recomp_background_colors_full(): whether Background Colors is Full Color (patches/sky_gradient.c).
extern "C" void recomp_background_colors_full(uint8_t* rdram, recomp_context* ctx) {
    (void)rdram;
    ctx->r2 = mp_background_colors_on() ? 1 : 0;
}

void marioparty2::init_config() {
    std::filesystem::path app_dir = recompui::file::get_app_folder_path();
    if (!app_dir.empty()) {
        std::filesystem::create_directories(app_dir);
    }

    recompui::config::GeneralTabOptions general_options{};
    general_options.has_rumble_strength = true;
    general_options.has_gyro_sensitivity = true;
    general_options.has_mouse_sensitivity = true;
    recomp::config::Config& general = recompui::config::create_general_tab(general_options);
    mp_board_options::add(general);
    mp_character_models::add(general);
    mp_window_text::add(general);
    mp_fast_forward::add(general);
    mp_rewind::add(general);
    mp_default_controls::set();
    recompui::config::create_controls_tab();
    recomp::config::Config& graphics = recompui::config::create_graphics_tab();
    mp_texture_filter::default_nearest(graphics);
    graphics.add_enum_option(
        see_through_models_option,
        "See-Through Models",
        "How a model the game draws see-through is drawn, such as what stands under Crane Game's beam, and the light "
        "the beam casts on the pipe."
        "<br/>"
        "<b>Smooth:</b> each pixel shows the model's nearest surface, blended once. "
        "<b>Original:</b> as on the console, where its surfaces overlap, at its seams and edges, it is blended twice, "
        "which draws light and dark lines over it, at a higher resolution as wide as at the console's.",
        see_through_models_options,
        SeeThroughModels::Smooth
    );
    // Called on load too. The Graphics tab also calls it for a change it only previews, which is left out: the setting
    // acts on load and on Apply, as the stock options do.
    graphics.add_option_change_callback(see_through_models_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
           recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary) {
                see_through_smooth.store(
                    static_cast<SeeThroughModels>(std::get<uint32_t>(cur_value)) == SeeThroughModels::Smooth,
                    std::memory_order_relaxed);
            }
        });
    graphics.add_enum_option(
        bg_zoom_2d_option,
        "2D Backgrounds",
        "How a 2D picture of the screen's size, behind a menu, a board's opening or a results screen, is shown in "
        "widescreen, and the minigames played on such a picture (Looney Lumberjacks' river bank, Coffin Congestion's room "
        "and others), zoomed with the players on it, and Rainbow Run's sky, zoomed behind its 3D. A minigame's or a "
        "board's own picture, the logos and the title "
        "are otherwise left as they are."
        "<br/>"
        "<b>Original (4:3):</b> keeps the whole picture, with black bars at the sides. "
        "<b>Zoom to Fill:</b> zooms in to fill the window's width, cutting off some of the top and bottom.",
        bg_zoom_2d_options,
        BgZoom2D::Zoom
    );
    graphics.add_option_change_callback(bg_zoom_2d_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
           recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary) {
                bg_zoom_2d.store(
                    static_cast<BgZoom2D>(std::get<uint32_t>(cur_value)),
                    std::memory_order_relaxed);
            }
        });
    mp_input_lag::add(graphics);
    mp_background_colors::add(graphics);
    recompui::config::create_sound_tab();
    recompui::config::create_mods_tab();
    recompui::config::finalize();
}

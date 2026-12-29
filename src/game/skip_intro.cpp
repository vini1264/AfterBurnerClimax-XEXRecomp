// SKIP INTRO: straight to PRESS START, without the rating, logos, licences and seizure warning

#include "game/skip_intro.h"

#include "app/app.h"
#include "app/panel.h"
#include "kernel/memory.h"
#include "xdk/hle.h"

PPC_EXTERN_FUNC(__imp__sub_822363E8);  // the first loading: each frame
PPC_EXTERN_FUNC(__imp__sub_82236990);  // drawn

namespace {

constexpr uint32_t kStep = 0;
constexpr uint32_t kNotShown = 0;  // draws nothing
constexpr uint32_t kLoaded = 3;    // waits for the animation to end
constexpr uint32_t kDone = 4;

bool g_skipping = false;  // the setting as the loading began

void DrawRow() {
    static const bool booted = skip_intro::g_enabled;
    if (app::panel::OptionRow("SKIP INTRO", skip_intro::g_enabled ? "ON" : "OFF")) {
        skip_intro::g_enabled = !skip_intro::g_enabled;
        app::Save();
    }
    if (skip_intro::g_enabled != booted) app::panel::SetHint("Skip Intro changes on the next start");
}

}  // namespace

void skip_intro::AddRow() {
    app::panel::AddRows({"PAUSE ON FOCUS LOSS", DrawRow, [] { g_enabled = false; }});
}

// all those screens are one animation, played while the game loads
PPC_FUNC(sub_822363E8) {
    uint32_t loading = uint32_t(ctx.r[3]);
    if (!kernel::R32(loading + kStep)) g_skipping = skip_intro::g_enabled;
    __imp__sub_822363E8(ctx, base);
    if (g_skipping && kernel::R32(loading + kStep) == kLoaded) kernel::W32(loading + kStep, kDone);
}

PPC_FUNC(sub_82236990) {
    uint32_t loading = uint32_t(ctx.r[3]);
    uint32_t step = kernel::R32(loading + kStep);
    if (g_skipping) kernel::W32(loading + kStep, kNotShown);
    __imp__sub_82236990(ctx, base);
    if (g_skipping) kernel::W32(loading + kStep, step);
}

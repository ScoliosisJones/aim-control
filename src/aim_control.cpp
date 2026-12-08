// Aim Control: how the stick input is routed while Link is in a subject-aiming state
// (bow, boomerang, hookshot, iron ball, copy rod).
//
// Both features hook daAlink_c::setBodyAngleToCamera. That function turns Link with the
// stick values it finds in mStickValue / mMoveValue / mStickAngle while aim input is held.
// The pre-hook decides how those values should look for this frame, and the post-hook puts
// the original values back so movement, animation and every other caller see the native
// left-stick state.
//
//  * Aim Movement: the right stick is substituted for the stick, so it aims. The left stick
//    keeps driving movement through the native code.
//  * Camera-relative aim: only when the host's free camera is on. The stick is zeroed so it
//    cannot turn Link, and Link's yaw is eased toward the camera's horizontal direction.
//
// The approach mirrors Dawnlight's aim_with_c_stick / face_camera_view_yaw.

#include "aim_control.hpp"
#include "service_imports.hpp"

#include "d/actor/d_a_alink.h"
#include "d/d_camera.h"
#include "d/d_com_inf_game.h"
#include "f_op/f_op_camera_mng.h"
#include "m_Do/m_Do_controller_pad.h"
#include "SSystem/SComponent/c_math.h"
#include "mods/svc/hook.hpp"

#if __has_include("dusk/config_var.hpp")
#include "dusk/config_var.hpp"
#define AIM_CONTROL_HAS_HOST_CONFIG 1
#endif

#include <algorithm>
#include <cmath>
#include <string_view>

namespace aim_control {

Config g_config;

namespace {

DEFINE_HOOK(&daAlink_c::setBodyAngleToCamera, AimControlBodyAngle);

enum class Mode { None, RightStickAim, CameraRelative };

// Saved stick state for one setBodyAngleToCamera call. The pre-hook pushes an entry on every
// call, active or not, so the post-hook always pops a matching entry, including for nested calls.
struct SavedSticks {
    daAlink_c* link = nullptr;
    float stickValue = 0.0f;
    float moveValue = 0.0f;
    s16 stickAngle = 0;
    s16 moveAngle = 0;
    bool active = false;
};
// Fixed-size stack. Nesting is one or two deep in practice; deeper pushes are tracked but not
// saved, and their post-hooks skip the restore. std::vector is avoided because MSVC's debug
// iterator internals fail to compile in this translation unit.
constexpr int kMaxSavedDepth = 8;
thread_local SavedSticks s_saved[kMaxSavedDepth];
thread_local int s_savedDepth = 0;

#if AIM_CONTROL_HAS_HOST_CONFIG
using GetConfigVarFn = dusk::config::ConfigVarBase* (*)(std::string_view);
GetConfigVarFn s_getConfigVar = nullptr;
bool s_configSymbolResolved = false;
#endif

void resolve_host_config_symbol() {
#if AIM_CONTROL_HAS_HOST_CONFIG
    if (s_configSymbolResolved || svc_hook == nullptr || svc_hook->resolve == nullptr) {
        return;
    }
    void* address = nullptr;
    if (svc_hook->resolve(mod_ctx, "dusk::config::GetConfigVar", &address, nullptr) == MOD_OK) {
        s_getConfigVar = reinterpret_cast<GetConfigVarFn>(address);
    }
    s_configSymbolResolved = true;
#endif
}

// The host's free camera setting, read by name. Absent on hosts without this symbol, which
// turns camera-relative aim off rather than guessing.
bool host_free_camera_enabled() {
#if AIM_CONTROL_HAS_HOST_CONFIG
    resolve_host_config_symbol();
    if (s_getConfigVar == nullptr) {
        return false;
    }
    // Look up each time so runtime changes to the setting are picked up.
    const auto* variable = s_getConfigVar("game.freeCamera");
    return variable != nullptr &&
           static_cast<const dusk::config::ConfigVar<bool>*>(variable)->getValue();
#else
    return false;
#endif
}

bool config_bool(ConfigVarHandle handle, bool fallback) {
    bool value = fallback;
    if (handle == 0 || svc_config == nullptr || svc_config->get_bool == nullptr ||
        svc_config->get_bool(mod_ctx, handle, &value) != MOD_OK)
    {
        return fallback;
    }
    return value;
}

int config_int(ConfigVarHandle handle, int fallback) {
    int64_t value = fallback;
    if (handle == 0 || svc_config == nullptr || svc_config->get_int == nullptr ||
        svc_config->get_int(mod_ctx, handle, &value) != MOD_OK)
    {
        return fallback;
    }
    return static_cast<int>(value);
}

// Native aiming subjects only. Horse riding, events, and the Hawkeye (which has its own
// camera path) keep native behavior.
bool is_aim_subject(const daAlink_c* link) {
    if (link == nullptr || link->checkHorseRide() || link->checkEventRun() ||
        link->mEquipItem == dItemNo_HAWK_ARROW_e)
    {
        return false;
    }

    switch (link->mProcID) {
    case daAlink_c::PROC_BOW_SUBJECT:
    case daAlink_c::PROC_BOOMERANG_SUBJECT:
    case daAlink_c::PROC_HOOKSHOT_SUBJECT:
    case daAlink_c::PROC_IRON_BALL_SUBJECT:
    case daAlink_c::PROC_COPY_ROD_SUBJECT:
        return true;
    default:
        return false;
    }
}

Mode choose_mode(const daAlink_c* link) {
    // Camera-relative aim needs the free camera. Its right stick belongs to the camera, so the
    // right stick cannot also aim. Lock-on keeps native facing.
    if (config_bool(g_config.cameraRelative, false) && host_free_camera_enabled() &&
        link->mTargetedActor == nullptr)
    {
        return Mode::CameraRelative;
    }
    if (config_bool(g_config.aimMovement, true)) {
        return Mode::RightStickAim;
    }
    return Mode::None;
}

// Same aim-space conversion Dawnlight uses: native subject angles are relative to the
// magnetic boots surface, not world up.
cXyz aim_vector_to_local(daAlink_c* link, cXyz vector) {
    if (link->checkMagneBootsOn()) {
        mDoMtx_multVecSR(link->getMagneBootsInvMtx(), &vector, &vector);
    }
    return vector;
}

void aim_with_right_stick(daAlink_c* link) {
    const float value = std::clamp(mDoCPd_c::getSubStickValue(PAD_1), 0.0f, 1.0f);
    if (value <= 0.05f) {
        link->mStickValue = 0.0f;
        link->mMoveValue = 0.0f;
        return;
    }

    link->mStickValue = value;
    link->mMoveValue = value;
    link->mStickAngle = static_cast<s16>(mDoCPd_c::getSubStickAngle(PAD_1) + 0x8000);
    link->mMoveAngle = static_cast<s16>(
        link->mStickAngle + dCam_getControledAngleY(dComIfGp_getCamera(link->field_0x317c)));
}

// Eases Link's yaw toward the camera's horizontal view direction. The step is a fraction of
// the remaining difference per frame, so the turn slows as it lines up.
void turn_toward_camera(daAlink_c* link) {
    auto* camera = dComIfGp_getCamera(link->field_0x317c);
    if (camera == nullptr) {
        return;
    }

    const cXyz direction = aim_vector_to_local(
        link, *fopCamM_GetCenter_p(camera) - *fopCamM_GetEye_p(camera));
    const f32 horizontal = JMAFastSqrt(SQUARE(direction.x) + SQUARE(direction.z));
    if (horizontal <= 0.001f) {
        return;
    }

    const s16 target = cM_atan2s(direction.x, direction.z);
    const float rate = std::clamp(static_cast<float>(config_int(g_config.turnPercent, 25)) / 100.0f,
                                  0.01f, 1.0f);
    const s16 remaining = static_cast<s16>(target - link->shape_angle.y);
    link->shape_angle.y = static_cast<s16>(
        link->shape_angle.y + static_cast<s16>(static_cast<float>(remaining) * rate));
    link->field_0x310c = link->shape_angle.y;  // face_camera_view_yaw keeps this in step too
}

// Logs only when the active mode changes, so the log shows which path ran without per-frame spam.
Mode s_loggedMode = Mode::None;

void log_mode_change(Mode mode) {
    if (mode == s_loggedMode || svc_log == nullptr) {
        return;
    }
    s_loggedMode = mode;
    switch (mode) {
    case Mode::RightStickAim:
        svc_log->info(mod_ctx, "Aim Control mode: right-stick aim");
        break;
    case Mode::CameraRelative:
        svc_log->info(mod_ctx, "Aim Control mode: camera-relative aim");
        break;
    default:
        svc_log->info(mod_ctx, "Aim Control mode: native");
        break;
    }
}

HookAction before_body_angle(ModContext*, void* args, void*, void*) {
    if (s_savedDepth < kMaxSavedDepth) {
        s_saved[s_savedDepth] = SavedSticks{};
    }
    ++s_savedDepth;
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (!is_aim_subject(link)) {
        return HOOK_CONTINUE;
    }

    const Mode mode = choose_mode(link);
    log_mode_change(mode);
    if (mode == Mode::None) {
        return HOOK_CONTINUE;
    }

    if (s_savedDepth <= kMaxSavedDepth) {
        s_saved[s_savedDepth - 1] = {link, link->mStickValue, link->mMoveValue, link->mStickAngle,
                                     link->mMoveAngle, true};
    }
    if (mode == Mode::RightStickAim) {
        aim_with_right_stick(link);
    } else {
        // Zero the stick so the native body-angle step adds no turn. Only the camera sets facing.
        link->mStickValue = 0.0f;
        link->mMoveValue = 0.0f;
        turn_toward_camera(link);
    }
    return HOOK_CONTINUE;
}

void after_body_angle(ModContext*, void*, void*, void*) {
    if (s_savedDepth == 0) {
        return;
    }
    --s_savedDepth;
    if (s_savedDepth >= kMaxSavedDepth) {
        return;  // overflowed push; nothing was saved for it
    }

    const SavedSticks saved = s_saved[s_savedDepth];
    if (!saved.active || saved.link == nullptr) {
        return;
    }

    saved.link->mStickValue = saved.stickValue;
    saved.link->mMoveValue = saved.moveValue;
    saved.link->mStickAngle = saved.stickAngle;
    saved.link->mMoveAngle = saved.moveAngle;
}

}  // namespace

ModResult install_hooks(ModError* error) {
    // Higher priority runs first, for pre- and post-hooks alike. Twilit Essentials' aim movement
    // hooks this function at -1200, and it also swaps the sticks. Aim Control must sit inside that
    // hook: its pre-hook runs after theirs, so its zeroed/swapped sticks win, and its post-hook
    // runs before theirs, so it restores the values it saved first. The same priority on both
    // sides would nest the pair wrongly and leave swapped sticks behind.
    HookOptions preOptions = HOOK_OPTIONS_INIT;
    preOptions.priority = -2000;
    HookOptions postOptions = HOOK_OPTIONS_INIT;
    postOptions.priority = 2000;

    ModResult result =
        mods::hook::add_pre<AimControlBodyAngle>(svc_hook, before_body_angle, &preOptions);
    if (result == MOD_OK) {
        result = mods::hook::add_post<AimControlBodyAngle>(svc_hook, after_body_angle, &postOptions);
    }
    if (result != MOD_OK) {
        return mods::set_error(error, result, "could not install Aim Control hooks");
    }
    return MOD_OK;
}

}  // namespace aim_control

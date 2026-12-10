// Aim Control: how the sticks behave while Link is in a subject-aiming state (bow, boomerang,
// hookshot, iron ball, copy rod).
//
// The approach follows Dawnlight's update_subject_aim / replace_*_subject. Each native subject proc is
// replaced for the frame when Aim Control applies. The replacement does what the native proc would do for
// movement (setSpeedAndAngleAtn, so the left stick walks Link), then runs the body-angle step with the
// stick values for the chosen mode, and finally restores the native stick values.
//
//  * Aim Movement: the right stick is fed to the body-angle step as the stick, so it aims. The left stick
//    keeps driving movement.
//  * Camera-relative aim: only when the host's free camera is on. The body-angle step gets zeroed sticks,
//    and Link's yaw eases toward the camera's horizontal direction. The left stick still moves Link.
//
// Gyro aim is a camera feature and is not touched here.

#include "aim_control.hpp"
#include "service_imports.hpp"

#include "global.h"
#include "d/actor/d_a_alink.h"
#include "d/actor/d_a_arrow.h"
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

DEFINE_HOOK(&daAlink_c::procBowSubject, AimControlBowSubjectHook);
DEFINE_HOOK(&daAlink_c::procBoomerangSubject, AimControlBoomerangSubjectHook);
DEFINE_HOOK(&daAlink_c::procHookshotSubject, AimControlHookshotSubjectHook);
DEFINE_HOOK(&daAlink_c::procIronBallSubject, AimControlIronBallSubjectHook);
DEFINE_HOOK(&daAlink_c::procCopyRodSubject, AimControlCopyRodSubjectHook);
DEFINE_HOOK(&daArrow_c::arrowShooting, AimControlArrowShootingHook);
DEFINE_HOOK(&daAlink_c::setBodyAngleToCamera, AimControlBodyAngleHook);
DEFINE_HOOK(&dCamera_c::lockonCamera, AimControlLockonCameraHook);

enum class Mode { None, RightStickAim, CameraRelative };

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

// Camera-relative turning: Link's facing eases toward the camera. It needs the free camera, and
// lock-on keeps native facing.
// The Iron Ball is excluded: its subject camera aims from the ball's position, so camera-relative aim would
// chase the ball's own chain lag. See the to-do item in the README.
bool camera_turn_active(const daAlink_c* link) {
    return config_bool(g_config.cameraRelative, false) && host_free_camera_enabled() &&
           link->mTargetedActor == nullptr && link->mProcID != daAlink_c::PROC_IRON_BALL_SUBJECT;
}

// Right-stick aim (Aim Movement) and camera-relative turning are independent. The camera turn can run
// with or without the right stick.
Mode choose_mode(const daAlink_c* link) {
    if (config_bool(g_config.aimMovement, true)) {
        return Mode::RightStickAim;
    }
    if (camera_turn_active(link)) {
        return Mode::CameraRelative;
    }
    return Mode::None;
}

// The mode for this frame, or None when the native proc should run unchanged.
Mode frame_mode(const daAlink_c* link) {
    return is_aim_subject(link) ? choose_mode(link) : Mode::None;
}

// Same aim-space conversion Dawnlight uses: native subject angles are relative to the
// magnetic boots surface, not world up.
cXyz aim_vector_to_local(daAlink_c* link, cXyz vector) {
    if (link->checkMagneBootsOn()) {
        mDoMtx_multVecSR(link->getMagneBootsInvMtx(), &vector, &vector);
    }
    return vector;
}

// The fraction of the remaining difference covered each frame. The setting is clamped to at least
// 50% so the turn finishes while the item is being readied.
float turn_rate() {
    return std::clamp(static_cast<float>(config_int(g_config.turnPercent, 50)) / 100.0f, 0.5f, 1.0f);
}

// Camera-relative aim. Before the native body-angle step, Link's yaw and pitch ease toward the camera's
// view direction. The native step then adds the player's input on top: stick, gyro, mouse and touch, with
// their sensitivity and inversion. The camera follow is not player input, so it is never scaled or inverted.
void ease_toward_camera(daAlink_c* link) {
    auto* camera = dComIfGp_getCamera(link->field_0x317c);
    if (camera == nullptr) {
        return;
    }
    const cXyz direction = aim_vector_to_local(
        link, *fopCamM_GetCenter_p(camera) - *fopCamM_GetEye_p(camera));
    if (direction.abs() <= 0.001f) {
        return;
    }

    const s16 targetYaw = cM_atan2s(direction.x, direction.z);
    const s16 targetPitch = cM_atan2s(-direction.y, direction.absXZ());
    const float rate = turn_rate();

    const s16 yawStep = static_cast<s16>(
        static_cast<float>(static_cast<s16>(targetYaw - link->shape_angle.y)) * rate);
    link->shape_angle.y = static_cast<s16>(link->shape_angle.y + yawStep);
    link->field_0x310c = link->shape_angle.y;

    const s16 pitchStep = static_cast<s16>(
        static_cast<float>(static_cast<s16>(targetPitch - link->mBodyAngle.x)) * rate);
    link->mBodyAngle.x = static_cast<s16>(link->mBodyAngle.x + pitchStep);
    link->field_0x310a = link->mBodyAngle.x;
}

// The native body-angle step for right-stick aim. The right stick is the stick for this step, and the
// stick state is restored afterward.
BOOL body_angle_for_right_stick(daAlink_c* link) {
    const f32 stickValue = link->mStickValue;
    const f32 moveValue = link->mMoveValue;
    const s16 stickAngle = link->mStickAngle;
    const s16 moveAngle = link->mMoveAngle;

    const f32 value = std::clamp(mDoCPd_c::getSubStickValue(PAD_1), 0.0f, 1.0f);
    if (value <= 0.05f) {
        link->mStickValue = 0.0f;
        link->mMoveValue = 0.0f;
    } else {
        link->mStickValue = value;
        link->mMoveValue = value;
        link->mStickAngle = static_cast<s16>(mDoCPd_c::getSubStickAngle(PAD_1) + 0x8000);
        link->mMoveAngle = static_cast<s16>(
            link->mStickAngle + dCam_getControledAngleY(dComIfGp_getCamera(link->field_0x317c)));
    }

    const BOOL result = link->setBodyAngleToCamera();
    link->mStickValue = stickValue;
    link->mMoveValue = moveValue;
    link->mStickAngle = stickAngle;
    link->mMoveAngle = moveAngle;
    return result;
}

// Lock-on follow. While z-targeting with the free camera on, the camera's yaw eases until the target
// is in front of Link, like a Dark Souls lock-on. Only the yaw changes; pitch and distance stay with the
// native lock-on camera. The C-stick is not read here, so it only switches targets.
void after_lockon_camera(ModContext*, void* args, void*, void*) {
    constexpr float kFollowRate = 0.15f;          // fraction of the remaining yaw covered each frame
    constexpr float kMinTargetDistance = 150.0f;  // closer than this, the target's direction is unstable
    // Inside this gap the camera is already behind Link, and the native camera's side choice would be
    // reversed by pushing further. Stop short so the side stays where the camera already is.
    constexpr int kDeadzone = 0x0E38;             // about 10 degrees
    // Beyond this gap the camera is nearly in front of the target, where the shortest turn is ambiguous.
    constexpr int kMaxFollowStep = 0x6000;        // 135 degrees

    auto* camera = mods::arg<dCamera_c*>(args, 0);
    if (camera == nullptr || camera->mpLockonTarget == nullptr || camera->mpPlayerActor == nullptr ||
        !config_bool(g_config.lockonFollow, false) || !host_free_camera_enabled())
    {
        return;
    }

    // Put the camera behind Link, on the side away from the target, so Link and the target are
    // framed the way a Dark Souls lock-on frames them. Skip when the target is too close for a stable
    // direction, which is where deku babas lunge and the camera ping-ponged.
    const cXyz player = camera->mpPlayerActor->current.pos;
    const cXyz toTarget = camera->mpLockonTarget->current.pos - player;
    const cXyz away(-toTarget.x, 0.0f, -toTarget.z);
    if (std::sqrt(away.x * away.x + away.z * away.z) < kMinTargetDistance) {
        return;
    }

    const s16 wanted = cSGlobe(away).U().Val();
    const s16 current = camera->mViewCache.mDirection.U().Val();
    const int gap = static_cast<s16>(wanted - current);
    // Nearly in front of the target, the shortest turn can go either way. Leave those frames to the
    // native camera. Nearly behind, the camera already has the framing, so do nothing.
    if (std::abs(gap) >= kMaxFollowStep || std::abs(gap) < kDeadzone) {
        return;
    }

    const auto step = static_cast<s16>(gap * kFollowRate);
    const cXyz center = camera->mViewCache.mCenter;
    camera->mViewCache.mDirection.U(cSAngle(static_cast<s16>(current + step)));
    camera->mViewCache.mEye = center + camera->mViewCache.mDirection.Xyz();
}

// Arrows fly to where the camera points, horizontally and vertically. The native launch position
// is kept as the origin. The direction comes from the camera's center ray, with a line check that
// stops at walls. Runs after the native shot is set up, as Dawnlight does.
void after_arrow_shooting(ModContext*, void* args, void*, void*) {
    auto* arrow = mods::arg<daArrow_c*>(args, 0);
    auto* link = daAlink_getAlinkActorClass();
    if (arrow == nullptr || link == nullptr || frame_mode(link) == Mode::None ||
        (arrow->mArrowType != daArrow_c::ARROW_TYPE_NORMAL &&
         arrow->mArrowType != daArrow_c::ARROW_TYPE_BOMB))
    {
        return;
    }
    auto* camera = dComIfGp_getCamera(link->field_0x317c);
    if (camera == nullptr) {
        return;
    }

    const cXyz eye = camera->mCamera.mEye;
    cXyz forward = camera->mCamera.mCenter - eye;
    if (forward.abs() <= 0.001f) {
        return;
    }
    forward.normalize();

    cXyz target = eye + forward * 10000.0f;
    dBgS_ArrowLinChk line;
    line.Set(&eye, &target, link);
    if (dComIfG_Bgsp().LineCross(&line)) {
        target = line.GetCross();
    }

    const f32 speedMagnitude = arrow->speed.abs();
    cXyz direction = target - arrow->current.pos;
    if (speedMagnitude <= 0.001f || direction.abs() <= 0.001f || direction.inprod(forward) <= 0.0f) {
        return;
    }
    direction.normalize();

    arrow->current.angle.x = cM_atan2s(direction.y, direction.absXZ());
    arrow->current.angle.y = cM_atan2s(direction.x, direction.z);
    arrow->shape_angle.x = -arrow->current.angle.x;
    arrow->shape_angle.y = arrow->current.angle.y;
    arrow->speed = direction * speedMagnitude;
}

// Dawnlight's keep-the-aim-speed helper: while holding forward aim, don't let the speed drop below
// the stick's target speed.
void normalize_forward_aim_speed(daAlink_c* link) {
    if (link->mTargetedActor != nullptr || !link->checkInputOnR()) {
        return;
    }

    const s16 moveDelta = link->mMoveAngle - link->shape_angle.y;
    if (cM_scos(moveDelta) < 0.99f || std::fabs(cM_ssin(moveDelta)) > 0.02f) {
        return;
    }

    const f32 targetSpeed = link->mMaxSpeed * link->mStickValue * link->mStickValue;
    if (link->mNormalSpeed >= 0.0f && link->mNormalSpeed < targetSpeed) {
        link->mNormalSpeed = targetSpeed;
    }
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

// Runs for every native body-angle step, with or without Aim Movement, so camera-relative aim works alone.
HookAction before_body_angle(ModContext*, void* args, void*, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    if (!is_aim_subject(link)) {
        return HOOK_CONTINUE;
    }
    log_mode_change(choose_mode(link));
    if (camera_turn_active(link)) {
        ease_toward_camera(link);
    }
    return HOOK_CONTINUE;
}

void update_move_animation(daAlink_c* link, u8 waitDirection, bool rightWait, bool ironBall) {
    const f32 morph = -1.0f;
    if (link->checkZeroSpeedF()) {
        link->onModeFlg(1);
        if (link->field_0x2f98 != waitDirection) {
            link->field_0x2f98 = waitDirection;
        }
        if (rightWait) {
            link->current.angle.y = link->shape_angle.y - 0x4000;
        }
    } else {
        link->offModeFlg(1);
    }

    if (ironBall && link->checkModeFlg(1)) {
        link->setIronBallBaseAnime();
    } else {
        link->setBlendAtnMoveAnime(morph);
    }
}

// One aiming frame: movement from the left stick, then the body-angle step for the mode.
// Returns whether the body-angle step reports the aim as active.
BOOL run_aim_frame(daAlink_c* link, Mode mode, u8 waitDirection, bool rightWait, bool ironBall) {
    if (ironBall && link->checkIronBallPreSwingAnime()) {
        link->mNormalSpeed = 0.0f;
    }

    // setSpeedAndAngleAtn turns the body toward the move direction. Put the facing back, so Link
    // keeps facing the aim while it moves.
    const s16 shapeYaw = link->shape_angle.y;
    link->setSpeedAndAngleAtn();
    link->shape_angle.y = shapeYaw;

    update_move_animation(link, waitDirection, rightWait, ironBall);
    const BOOL aimed = body_angle_for_right_stick(link);
    if (mode == Mode::RightStickAim) {
        normalize_forward_aim_speed(link);
    }
    return aimed;
}

HookAction replace_bow_subject(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const Mode mode = frame_mode(link);
    if (mode != Mode::RightStickAim) {
        return HOOK_CONTINUE;
    }
    log_mode_change(mode);

    link->setDoStatus(BUTTON_STATUS_BACK);
    if (!link->checkNextAction(0) && run_aim_frame(link, mode, 3, true, false)) {
        link->setBowSight();
    }
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

HookAction replace_boomerang_subject(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const Mode mode = frame_mode(link);
    if (mode != Mode::RightStickAim) {
        return HOOK_CONTINUE;
    }
    log_mode_change(mode);

    if (!link->checkItemActorPointer()) {
        *static_cast<int*>(retval) = 1;
        return HOOK_SKIP_ORIGINAL;
    }
    if (link->checkBoomerangReadyAnime()) {
        link->setDoStatus(BUTTON_STATUS_BACK);
    }
    link->setShapeAngleToAtnActor(0);

    if (!link->checkNextAction(0)) {
        if (run_aim_frame(link, mode, 3, false, false)) {
            link->setBoomerangSight();
        }
    } else {
        link->mSight.offDrawFlg();
    }
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

HookAction replace_hookshot_subject(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const Mode mode = frame_mode(link);
    if (mode != Mode::RightStickAim) {
        return HOOK_CONTINUE;
    }
    log_mode_change(mode);

    if (link->checkHookshotWait()) {
        link->setDoStatus(BUTTON_STATUS_BACK);
    }
    link->setShapeAngleToAtnActor(0);
    link->mSight.offDrawFlg();

    if (!link->checkNextAction(0)) {
        if (link->checkHookshotWait()) {
            if (run_aim_frame(link, mode, 2, false, false)) {
                link->setHookshotSight();
            }
            dComIfGp_clearPlayerStatus0(0, 0x40000);
        } else {
            dComIfGp_setPlayerStatus0(0, 0x40000);
        }
    }
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

HookAction replace_iron_ball_subject(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const Mode mode = frame_mode(link);
    if (mode != Mode::RightStickAim) {
        return HOOK_CONTINUE;
    }
    log_mode_change(mode);

    if (link->checkIronBallAnime()) {
        link->setDoStatus(BUTTON_STATUS_BACK);
    }
    link->setShapeAngleToAtnActor(0);

    if (!link->checkNextAction(0) && link->itemButton() && link->mItemVar0.field_0x3018 == 2) {
        run_aim_frame(link, mode, 2, false, true);
    }
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

HookAction replace_copy_rod_subject(ModContext*, void* args, void* retval, void*) {
    auto* link = mods::arg<daAlink_c*>(args, 0);
    const Mode mode = frame_mode(link);
    if (mode != Mode::RightStickAim) {
        return HOOK_CONTINUE;
    }
    log_mode_change(mode);

    if (!link->checkItemActorPointer()) {
        *static_cast<int*>(retval) = 1;
        return HOOK_SKIP_ORIGINAL;
    }
    if (link->checkCopyRodReadyAnime()) {
        link->setDoStatus(BUTTON_STATUS_BACK);
    }
    link->setShapeAngleToAtnActor(0);

    if (!link->checkNextAction(0)) {
        if (run_aim_frame(link, mode, 3, false, false)) {
            link->setCopyRodSight();
        }
    } else {
        link->mSight.offDrawFlg();
    }
    *static_cast<int*>(retval) = 1;
    return HOOK_SKIP_ORIGINAL;
}

}  // namespace

ModResult install_hooks(ModError* error) {
    HookOptions options = HOOK_OPTIONS_INIT;
    ModResult result = mods::hook::add_pre<AimControlBowSubjectHook>(svc_hook, replace_bow_subject, &options);
    if (result == MOD_OK) {
        result = mods::hook::add_pre<AimControlBoomerangSubjectHook>(svc_hook, replace_boomerang_subject, &options);
    }
    if (result == MOD_OK) {
        result = mods::hook::add_pre<AimControlHookshotSubjectHook>(svc_hook, replace_hookshot_subject, &options);
    }
    if (result == MOD_OK) {
        result = mods::hook::add_pre<AimControlIronBallSubjectHook>(svc_hook, replace_iron_ball_subject, &options);
    }
    if (result == MOD_OK) {
        result = mods::hook::add_pre<AimControlCopyRodSubjectHook>(svc_hook, replace_copy_rod_subject, &options);
    }
    if (result == MOD_OK) {
        result = mods::hook::add_pre<AimControlBodyAngleHook>(svc_hook, before_body_angle, &options);
    }
    if (result == MOD_OK) {
        result = mods::hook::add_post<AimControlArrowShootingHook>(svc_hook, after_arrow_shooting, &options);
    }
    if (result == MOD_OK) {
        result = mods::hook::add_post<AimControlLockonCameraHook>(svc_hook, after_lockon_camera, &options);
    }
    if (result != MOD_OK) {
        return mods::set_error(error, result, "could not install Aim Control hooks");
    }
    return MOD_OK;
}

}  // namespace aim_control

#pragma once

#include "mods/service.hpp"
#include "mods/svc/config.h"

namespace aim_control {

// Mod-scoped config variables, registered in mod_initialize. Handles stay valid until the mod
// unloads.
struct Config {
    ConfigVarHandle aimMovement = 0;      // bool: left stick moves, right stick aims
    ConfigVarHandle cameraRelative = 0;   // bool: Link turns toward the camera (needs free camera)
    ConfigVarHandle turnPercent = 0;      // int 1..100: how fast Link turns toward the camera
    ConfigVarHandle lockonFollow = 0;     // bool: camera turns to keep the z-target in view (needs free camera)
};
extern Config g_config;

// Installs the setBodyAngleToCamera hooks. Called once from mod_initialize after config
// registration and after the service imports are resolved.
ModResult install_hooks(ModError* error);

}  // namespace aim_control

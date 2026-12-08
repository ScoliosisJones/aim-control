#include "service_imports.hpp"
#include "aim_control.hpp"

#include "mods/service.hpp"
#include "mods/svc/config.h"
#include "mods/svc/hook.h"
#include "mods/svc/log.h"
#include "mods/svc/ui.h"

DEFINE_MOD();

IMPORT_SERVICE(ConfigService, svc_config);
IMPORT_SERVICE(HookService, svc_hook);
IMPORT_SERVICE(LogService, svc_log);
IMPORT_SERVICE(UiService, svc_ui);

namespace {

ModResult register_config(ModError* error) {
    using aim_control::g_config;

    ConfigVarDesc aimMovement = CONFIG_VAR_DESC_INIT;
    aimMovement.name = "aim_movement";
    aimMovement.type = CONFIG_VAR_BOOL;
    aimMovement.default_bool = true;

    ConfigVarDesc cameraRelative = CONFIG_VAR_DESC_INIT;
    cameraRelative.name = "camera_relative_aim";
    cameraRelative.type = CONFIG_VAR_BOOL;
    cameraRelative.default_bool = false;

    ConfigVarDesc turnPercent = CONFIG_VAR_DESC_INIT;
    turnPercent.name = "camera_turn_percent";
    turnPercent.type = CONFIG_VAR_INT;
    turnPercent.default_int = 50;

    ModResult result = svc_config->register_var(mod_ctx, &aimMovement, &g_config.aimMovement);
    if (result == MOD_OK) {
        result = svc_config->register_var(mod_ctx, &cameraRelative, &g_config.cameraRelative);
    }
    if (result == MOD_OK) {
        result = svc_config->register_var(mod_ctx, &turnPercent, &g_config.turnPercent);
    }
    if (result != MOD_OK) {
        return mods::set_error(error, result, "could not register Aim Control settings");
    }
    return MOD_OK;
}

ModResult build_panel(ModContext*, UiElementHandle panel, void*, ModError*) {
    using aim_control::g_config;

    svc_ui->pane_add_section(mod_ctx, panel, "Aiming");

    UiControlDesc aimMovement = UI_CONTROL_DESC_INIT;
    aimMovement.kind = UI_CONTROL_TOGGLE;
    aimMovement.label = "Aim Movement";
    aimMovement.help_rml =
        "Move with the left stick while aiming a bow, boomerang, hookshot, iron ball or copy rod. "
        "The right stick aims.";
    aimMovement.binding = UI_BINDING_CONFIG_VAR;
    aimMovement.config_var = g_config.aimMovement;
    svc_ui->pane_add_control(mod_ctx, panel, &aimMovement, nullptr);

    UiControlDesc cameraRelative = UI_CONTROL_DESC_INIT;
    cameraRelative.kind = UI_CONTROL_TOGGLE;
    cameraRelative.label = "Camera-Relative Aim";
    cameraRelative.help_rml =
        "Requires Free Camera. While aiming, Link's facing eases toward the camera's direction. "
        "Link's facing eases toward the camera while aiming. The right stick still aims when Aim Movement is on.";
    cameraRelative.binding = UI_BINDING_CONFIG_VAR;
    cameraRelative.config_var = g_config.cameraRelative;
    svc_ui->pane_add_control(mod_ctx, panel, &cameraRelative, nullptr);

    UiControlDesc turnSpeed = UI_CONTROL_DESC_INIT;
    turnSpeed.kind = UI_CONTROL_NUMBER;
    turnSpeed.label = "Camera Turn Speed";
    turnSpeed.help_rml = "How quickly Link turns toward the camera. Higher is faster.";
    turnSpeed.binding = UI_BINDING_CONFIG_VAR;
    turnSpeed.config_var = g_config.turnPercent;
    turnSpeed.min = 50;  // below 50% the turn is too slow to finish readying the item before aim starts
    turnSpeed.max = 100;
    turnSpeed.step = 1;
    turnSpeed.suffix = "%";
    svc_ui->pane_add_control(mod_ctx, panel, &turnSpeed, nullptr);

    return MOD_OK;
}

}  // namespace

extern "C" {

MOD_EXPORT ModResult mod_initialize(ModError* error) {
    if (auto result = register_config(error); result != MOD_OK) {
        return result;
    }
    if (auto result = aim_control::install_hooks(error); result != MOD_OK) {
        return result;
    }

    UiModsPanelDesc panel = UI_MODS_PANEL_DESC_INIT;
    panel.build = build_panel;
    if (auto result = svc_ui->register_mods_panel(mod_ctx, &panel); result != MOD_OK) {
        return mods::set_error(error, result, "could not register Aim Control panel");
    }

    svc_log->info(mod_ctx, "Aim Control initialized");
    return MOD_OK;
}

MOD_EXPORT ModResult mod_update(ModError*) {
    return MOD_OK;
}

MOD_EXPORT ModResult mod_shutdown(ModError*) {
    // Hooks, config variables and the panel are released by the loader on unload.
    return MOD_OK;
}

}  // extern "C"

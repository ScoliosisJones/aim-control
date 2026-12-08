#pragma once

#include "mods/service.hpp"
#include "mods/svc/config.h"
#include "mods/svc/hook.h"
#include "mods/svc/log.h"
#include "mods/svc/ui.h"

// Defined in mod.cpp via IMPORT_SERVICE.
extern const ConfigService* svc_config;
extern const HookService* svc_hook;
extern const LogService* svc_log;
extern const UiService* svc_ui;

# Luau UI, конфигурация и профили

Дата проверки: 2026-12-27.

## 1. Ответственность Luau

Luau script отвечает за пользовательский интерфейс и конфигурацию. Он не должен опрашивать контроллер или выполнять высокочастотную фильтрацию.

Luau:
- показывает страницы настроек;
- читает и сохраняет значения через vise.storage;
- проверяет и мигрирует сохранённую схему;
- отправляет выбранную конфигурацию native plugin через Event Bus;
- получает статус устройства, capabilities и ошибки;
- отображает активный профиль;
- запускает действия UI, например reset profile.

Native C++:
- владеет SDL backend;
- читает buttons, axes, touchpads и sensors;
- выполняет calibration и mapping;
- управляет camera hook;
- валидирует каждое входящее config event;
- возвращает фактический runtime status.

Не передавать SDL_Gamepad pointer, C++ object pointer или указатели на game memory через Event Bus. Bridge использует JSON payload.

## 2. UI Kit

Документация:
- [VISE UI Kit](https://github.com/letilav0/VISE/blob/main/docs/ui/kit.md)
- [VISE Modding Guide](https://github.com/letilav0/VISE/blob/main/docs/modding-guide.md)
- [UI Kit examples](https://github.com/letilav0/VISE/tree/main/scripts/examples)

Основные вызовы:
- require("ui_kit")
- UI.page({ title = ..., save = ..., tabs = ... })
- UI.toggle(label, value, on_change, opts)
- UI.slider(label, { min, max, step, value, id = ... }, on_change)
- UI.choice(label, options, index, on_change, opts)
- UI.action(label, callback, opts)
- UI.header(label)
- UI.info(label, value)
- UI.submenu(...)
- UI.register("Steam Controller", page, { desc = ... })
- UI.tick(dt)

UI.register помещает страницу в общий раздел Mods page. Типичный способ открыть интерфейс VISE — F7 или LB+RB, в зависимости от конфигурации host.

Использовать UI Kit, а не создавать собственный overlay, если текущая версия VISE UI Kit покрывает нужные настройки.

Для persistence использовать page save key и row IDs. Проверить фактическую версию UI Kit в установленном VISE runtime, потому что названия и параметры могут меняться между версиями.

## 3. Таблица интерфейса

Рекомендуемые страницы и controls:

| Страница | Элемент | Тип UI | Связанные поля |
|---|---|---|---|
| General | Enable SteamControllerVI | toggle | global_enabled |
| General | Active profile | choice | active_profile |
| General | Auto profile | toggle | auto_profile_enabled |
| General | Device status | info | status.device_connected |
| General | Active backend | info | status.backend_name |
| Left Touchpad | Mode | choice | left_touchpad.mode |
| Left Touchpad | Algorithm | choice | left_touchpad.algorithm |
| Left Touchpad | Sensitivity X/Y | sliders | left_touchpad.sensitivity_x/y |
| Left Touchpad | Deadzone | slider | left_touchpad.deadzone |
| Left Touchpad | Click required | toggle | left_touchpad.click_required |
| Right Touchpad | Mode | choice | right_touchpad.mode |
| Right Touchpad | Sensitivity X/Y | sliders | right_touchpad.sensitivity_x/y |
| Right Touchpad | Deadzone | slider | right_touchpad.deadzone |
| Right Touchpad | Smoothing | slider | right_touchpad.smoothing |
| Right Touchpad | Acceleration | slider | right_touchpad.acceleration |
| Right Touchpad | Invert X/Y | toggles | right_touchpad.invert_x/y |
| Gyro | Activation | choice | gyro.activation |
| Gyro | Sensitivity X/Y | sliders | gyro.sensitivity_x/y |
| Gyro | Deadzone | slider | gyro.deadzone |
| Gyro | Smoothing | slider | gyro.smoothing |
| Gyro | Invert X/Y | toggles | gyro.invert_x/y |
| Gyro | Calibrate | action | Request event |
| Rear Paddles | Four button actions | choice each | rear_paddles.* |
| Haptics | Enabled | toggle | haptics.enabled |
| Haptics | Intensity | slider | haptics.intensity |
| Profiles | Save current as profile | action | profile management |
| Profiles | Reset profile | action | defaults |
| Diagnostics | Backend status | info | status |
| Diagnostics | Capabilities | info | capabilities |
| Diagnostics | Camera hook status | info | status.camera_hook_state |

## 4. Touchpad modes

Left pad:
- disabled;
- dpad;
- joystick;
- radial_menu (optional future mode).

Right pad:
- disabled;
- mouse_look;
- joystick.

Mouse Look and Joystick are exclusive modes. Do not send both camera delta and right stick output from the same pad unless a deliberate split mode is implemented and tested.

D-pad mapping:
- 4-way or 8-way;
- center deadzone;
- hysteresis at sector boundaries;
- optional click-required;
- optional diagonal priority.

Joystick mapping:
- center origin;
- radial deadzone;
- response curve;
- optional axis inversion;
- smoothing.

Touchpad x/y comes from SDL normalized coordinates. Convert to centered coordinates only in Mapper:

~~~cpp
const float centered_x = (touch_x * 2.0F) - 1.0F;
const float centered_y = (touch_y * 2.0F) - 1.0F;
~~~

For relative camera mode, use sample-to-sample movement. Do not use absolute pad position as camera angle.

## 5. Gyro activation

Allowed activation values:
- off;
- always;
- while_touching_right_pad;
- while_aiming;
- while_holding_modifier.

while_aiming needs a verified game context source. Until one is implemented, disable this option or mark it experimental in UI. Do not let UI imply it works if the native game state detector is not available.

Modifier activation should be implemented as Mapper condition. The modifier can be a selected paddle, bumper or other supported logical button.

## 6. Four independent paddles

Required binding IDs:
- left_upper;
- left_lower;
- right_upper;
- right_lower.

Each paddle config:
- enabled;
- action;
- activation;
- optional modifier/layer.

Activation:
- press — trigger on rising edge;
- hold — keep action active while physical button remains pressed.

Suggested first action set:
- none;
- face_a;
- face_b;
- face_x;
- face_y;
- left_shoulder;
- right_shoulder;
- view;
- menu;
- left_stick_click;
- right_stick_click;
- dpad_up;
- dpad_down;
- dpad_left;
- dpad_right;
- layer_modifier.

Do not expose unsupported actions. The action list depends on the selected GameControlSink. For example, an action name such as sprint or jump is not automatically a valid game action: it needs a verified GTA control binding or a verified keyboard/mouse mapping. Store logical action names and map them through the selected output backend.

Physical paddle input and output mapping are different concepts. SDL tells the plugin which paddle was pressed. The config determines what logical action that paddle should generate.

## 7. Recommended JSON schema v2

The following is the target configuration model. It is not yet the current config/default.json in the repository. The repository currently has schema_version 1 and two rear actions. Add a migration before switching defaults.

~~~json
{
  "schema_version": 2,
  "global_enabled": true,
  "active_profile": "default",
  "auto_profile_enabled": false,
  "diagnostics_enabled": false,
  "profiles": {
    "default": {
      "left_touchpad": {
        "enabled": true,
        "mode": "dpad",
        "algorithm": "radial",
        "sensitivity_x": 1.0,
        "sensitivity_y": 1.0,
        "deadzone": 0.08,
        "smoothing": 0.0,
        "click_required": false,
        "eight_way": true
      },
      "right_touchpad": {
        "enabled": true,
        "mode": "mouse_look",
        "sensitivity_x": 1.0,
        "sensitivity_y": 1.0,
        "deadzone": 0.0,
        "smoothing": 0.10,
        "acceleration": 0.0,
        "invert_x": false,
        "invert_y": false,
        "max_step": 8.0
      },
      "gyro": {
        "enabled": true,
        "activation": "while_touching_right_pad",
        "sensitivity_x": 1.0,
        "sensitivity_y": 1.0,
        "deadzone": 0.02,
        "smoothing": 0.10,
        "invert_x": false,
        "invert_y": false,
        "calibration_seconds": 1.0
      },
      "rear_paddles": {
        "left_upper": {
          "enabled": true,
          "action": "none",
          "activation": "press",
          "modifier": null
        },
        "left_lower": {
          "enabled": true,
          "action": "none",
          "activation": "press",
          "modifier": null
        },
        "right_upper": {
          "enabled": true,
          "action": "none",
          "activation": "press",
          "modifier": null
        },
        "right_lower": {
          "enabled": true,
          "action": "none",
          "activation": "press",
          "modifier": null
        }
      },
      "haptics": {
        "enabled": true,
        "mode": "basic_rumble",
        "intensity": 0.7,
        "duration_ms": 40
      }
    }
  }
}
~~~

### Validation ranges

| Setting | Min | Max | Default |
|---|---:|---:|---:|
| touchpad sensitivity | 0.1 | 5.0 | 1.0 |
| gyro sensitivity | 0.1 | 5.0 | 1.0 |
| touchpad deadzone | 0.0 | 0.4 | 0.08 |
| gyro deadzone | 0.0 | 0.2 | 0.02 |
| smoothing | 0.0 | 0.95 | 0.10 |
| acceleration | 0.0 | 2.0 | 0.0 |
| max_step | 0.1 | 100.0 | 8.0 |
| calibration_seconds | 0.5 | 5.0 | 1.0 |
| haptic intensity | 0.0 | 1.0 | 0.7 |
| haptic duration_ms | 5 | 500 | 40 |

These are recommended UI guards, not device hardware limits. Tune after game testing. Validate finite values and reject NaN/Inf.

### Enum values

| Field | Allowed values |
|---|---|
| left_touchpad.mode | disabled, dpad, joystick, radial_menu |
| right_touchpad.mode | disabled, mouse_look, joystick |
| left_touchpad.algorithm | radial, hybrid, absolute |
| gyro.activation | off, always, while_touching_right_pad, while_aiming, while_holding_modifier |
| rear_paddles.activation | press, hold |
| haptics.mode | off, basic_rumble, device_specific |
| action | action names supported by active GameControlSink |

Unknown enum value:
- reject field;
- report a field-level config error;
- preserve previous valid value;
- do not silently map unknown input to a different action.

## 8. Schema v1 to v2 migration

The native implementation in `native/src/controller_config.cpp` accepts both schema versions. A successful v1 parse returns a v2 in-memory model and sets the migration flag. The caller must persist the result only when parsing and native validation succeed.

The old repository schema v1 stores one action and one enabled flag per side. The implemented migration is explicit:

1. Copy each side's enabled flag to both paddles on that side.
2. Preserve `left_action` on `left_lower` and `right_action` on `right_lower`.
3. Set `left_upper` and `right_upper` actions to `none`.
4. Preserve old touchpad, gyro and haptics values where an equivalent v2 setting exists.
5. Map legacy right-touchpad `mouse` to `mouse_look`.
6. Map legacy gyro `always_on` to `always`.
7. Reject unsupported legacy modes instead of silently changing their meaning.
8. Validate the complete migrated model before returning success.

The old format cannot tell which physical paddle held the side-level action. Mapping the action to the lower paddle is a documented deterministic rule, not a claim about the previous physical mapping. The parser returns a warning so the user can review it.

A saved `while_aiming` gyro preference is preserved. The migration warning states that the runtime must still mark this activation mode unavailable until a verified GTA VI aim-state source exists.

See [Configuration core implementation](CONFIGURATION_IMPLEMENTATION.md) for the parser limits, dependency pin and test coverage.

## 9. Native / Luau Event Bus contract

Event names:
- steamcontroller:config
- steamcontroller:status
- steamcontroller:capabilities
- steamcontroller:request_calibration
- steamcontroller:profile_changed
- steamcontroller:diagnostic

JSON payloads are UTF-8. VISE ABI limits:
- VISE_EVENT_MAX_NAME_BYTES = 128;
- VISE_EVENT_MAX_PAYLOAD_BYTES = 32768.

The native ABI callback receives borrowed string views. Copy payload data before returning if it is needed later. Never store the borrowed pointer after callback return.

Config direction:
1. UI edits a Luau config table.
2. Validate known keys/ranges in Luau for immediate feedback.
3. Save config in vise.storage.
4. Emit steamcontroller:config with JSON-compatible payload.
5. Native callback parses payload.
6. Native validates again independently.
7. Native builds immutable ControllerConfig.
8. Native atomically publishes new config snapshot.
9. Native emits status/capability update if needed.

Status direction:
1. Native detects device / backend / hook changes.
2. Native serializes current status.
3. Native emits steamcontroller:status and steamcontroller:capabilities.
4. Luau receives events on script tick.
5. UI state updates and displays warnings.

Native config validation is mandatory. Luau validation is for user experience, not trust.

## 10. C++ Event Bus callback skeleton

Exact field offsets must be checked against host->size before use. This example assumes ABI 1.3+ host table and should be adapted to the current installed SDK.

~~~cpp
#include <vise.h>
#include <string>

void VISE_CALL on_config_event(
    void* user,
    vise_str_view_t name,
    vise_str_view_t payload_json)
{
    auto* state = static_cast<PluginState*>(user);
    if (!state || !name.data || !payload_json.data) {
        return;
    }

    // Copy borrowed payload before callback returns.
    std::string payload(
        payload_json.data,
        payload_json.len);

    // Parse using the project's selected JSON library.
    // Validate schema, types, enum values and all float ranges.
    // Publish an immutable ControllerConfig snapshot.
}
~~~

The PluginState type and JSON parser are implementation choices. Do not throw exceptions across the C ABI callback. Catch parser and allocation errors inside the callback boundary.

## 11. Luau storage and UI skeleton

This is a schematic example. Confirm the exact UI Kit module version and functions against installed VISE scripts.

~~~lua
local UI = require("ui_kit")

local STORAGE_KEY = "config_v2"
local DEFAULT_CONFIG = {
    schema_version = 2,
    global_enabled = true,
    active_profile = "default",
    auto_profile_enabled = false,
    profiles = {
        default = {
            left_touchpad = {
                enabled = true,
                mode = "dpad",
                deadzone = 0.08,
                sensitivity_x = 1.0,
                sensitivity_y = 1.0
            },
            right_touchpad = {
                enabled = true,
                mode = "mouse_look",
                sensitivity_x = 1.0,
                sensitivity_y = 1.0
            },
            gyro = {
                enabled = true,
                activation = "while_touching_right_pad",
                sensitivity_x = 1.0,
                sensitivity_y = 1.0,
                deadzone = 0.02
            },
            rear_paddles = {
                left_upper = { enabled = true, action = "none", activation = "press" },
                left_lower = { enabled = true, action = "none", activation = "press" },
                right_upper = { enabled = true, action = "none", activation = "press" },
                right_lower = { enabled = true, action = "none", activation = "press" }
            },
            haptics = {
                enabled = true,
                intensity = 0.7
            }
        }
    }
}

local config = vise.storage.get(STORAGE_KEY) or DEFAULT_CONFIG
local runtime_status = {
    device_connected = false,
    backend_initialized = false,
    camera_hook_state = "not_checked"
}

local function send_config()
    -- Production version must validate and serialize the full schema.
    vise.events.emit("steamcontroller:config", config)
    vise.storage.set(STORAGE_KEY, config)
end

vise.events.on("steamcontroller:status", function(payload)
    runtime_status = payload or runtime_status
end)

vise.events.on("steamcontroller:capabilities", function(payload)
    -- Replace capability snapshot; UI should display unavailable fields as disabled.
end)

local page = UI.page({
    title = "Steam Controller",
    tabs = {
        {
            name = "General",
            rows = {
                UI.header("Controller"),
                UI.toggle("Enabled", config.global_enabled, function(value)
                    config.global_enabled = value
                    send_config()
                end, {
                    desc = "Enable or disable SteamControllerVI mapping."
                }),
                UI.info("Device", runtime_status.device_connected and "Connected" or "Not connected"),
                UI.info("Backend", runtime_status.backend_initialized and "Ready" or "Unavailable")
            }
        },
        {
            name = "Touchpads",
            rows = {
                UI.header("Right Touchpad"),
                UI.choice("Mode", { "Disabled", "Mouse Look", "Joystick" }, 2,
                    function(text, index)
                        local modes = { "disabled", "mouse_look", "joystick" }
                        config.profiles[config.active_profile].right_touchpad.mode = modes[index]
                        send_config()
                    end)
            }
        }
    }
})

UI.register("Steam Controller", page, {
    desc = "Steam Controller 2026 input settings"
})

UI.open_with(page, { key = "F7", pad = { "LB", "RB" } })
vise.on_tick(UI.tick)
~~~

For a page, tabs use objects with name and rows fields. UI.info takes a text value, not a callback. UI.choice callback receives text and index. The page save key and row IDs make UI Kit persist row values. The production example above deliberately does not set a page save key or row IDs for config fields. In that design, vise.storage is the only persistent source of truth; each UI callback updates the config table, sends the native event and saves the table. This avoids two independent stores becoming inconsistent.

An alternative is to let UI Kit persist row values: set page save and stable row IDs, then read the current tab with page:list():value(id) and synchronize those values to the full config model. Do not mix the two persistence strategies without an explicit reconciliation step.

Практические требования к production UI:
- UI callbacks изменяют только Luau config и отправляют config event;
- частые события не должны отправляться при каждом slider pixel change, если UI Kit уже вызывает on_change на каждом update; добавить debounce/coalescing на стороне Luau или native;
- status info обновляется из runtime events;
- недоступные hardware features отображаются disabled с причиной;
- при невалидном config показывается понятная ошибка;
- Reset должен отправлять defaults и сохранять конфигурацию;
- при отсутствии устройства UI остаётся доступен.

## 12. Профили

Начальные профили:
- default;
- on_foot;
- aiming;
- driving;
- flying.

В первой версии switching manual. Auto profile только после проверки game-state source.

Профиль хранит настройки полного Mapper, а не отдельные дублирующие копии UI. Вся конфигурация профиля передаётся одним событием.

Рекомендуемая логика:
- изменение active_profile переключает immutable profile snapshot;
- смена профиля очищает transient states: touchpad origin, gyro filter history if needed, delta mailbox;
- после смены профиля отправляется полный config payload;
- выключенные features остаются false независимо от capabilities;
- недоступные features не включаются автоматически при reconnect.

Для автоматических профилей сначала подтвердить источники:
- on foot: game player state;
- aiming: verified aim state;
- driving: verified player-in-vehicle state;
- flying: verified aircraft / flight state.

Не придумывать native hashes. Идентификаторы и поведение game natives сверять по текущему VISE native map и target build.

## 13. Modifier layers

Опциональная feature после базовой mapping:
- один физический button или paddle может работать как modifier;
- при нажатом modifier выбирается слой action map;
- не разрешать циклические modifiers;
- определить приоритет: modifier layer выше обычного binding;
- при disconnect сбросить слой;
- тестировать взаимодействие tap/hold, особенно если одна кнопка используется в двух ролях.

Для первой release можно отложить layers. Четыре независимых paddles должны работать и без них.

## 14. Config storage

Вариант хранения:
- Luau owns user-editable JSON table;
- vise.storage сохраняет JSON-compatible values;
- native plugin получает snapshot через Event Bus;
- C++ не пишет напрямую в тот же storage key.

Соблюдать лимит VISE storage для одного script payload. Текущая Modding Guide указывает cap 64 KiB на script storage. Не хранить telemetry history и raw sensor streams в storage.

Нужны:
- schema_version;
- migration;
- validation;
- default recovery;
- safe save;
- active profile fallback;
- защиту от неизвестных полей;
- стабильные row IDs в UI.

## 15. UI acceptance checklist

- [ ] UI появляется в Mods page.
- [ ] UI открывается через текущую VISE комбинацию клавиш/gamepad.
- [ ] Каждая страница доступна.
- [ ] Все slider ranges совпадают с native validation.
- [ ] Все dropdown options совпадают с native enums.
- [ ] Четыре paddles показываются отдельно.
- [ ] Недоступные features disabled с объяснением.
- [ ] Config сохраняется после перезапуска.
- [ ] Config сохраняется после Luau reload.
- [ ] Schema v1 мигрируется корректно.
- [ ] Invalid JSON / value не ломает native plugin.
- [ ] Native отправляет status events.
- [ ] UI показывает фактический backend и hook status.
- [ ] При отключении контроллера UI остаётся рабочим.
- [ ] Reset defaults восстанавливает проверенные настройки.

## 16. References

- [VISE UI Kit](https://github.com/letilav0/VISE/blob/main/docs/ui/kit.md)
- [VISE ABI](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE Modding Guide](https://github.com/letilav0/VISE/blob/main/docs/modding-guide.md)
- [VISE example UI settings script](https://github.com/letilav0/VISE/blob/main/scripts/examples/ui_kit_settings.luau)
- [VISE UI Kit library](https://github.com/letilav0/VISE/blob/main/scripts/lib/ui_kit.luau)
- [SteamControllerVI config defaults](https://github.com/alex-p-nesterov/SteamControllerVI/blob/main/config/default.json)
- [SteamControllerVI config header](https://github.com/alex-p-nesterov/SteamControllerVI/blob/main/native/include/controller_config.hpp)

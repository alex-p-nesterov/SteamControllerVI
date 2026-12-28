# Тестирование, диагностика и выпуск

Дата документа: 2026-12-28.

## 1. Цель

Тестирование должно доказать, что каждая функция:
- работает на настоящем Steam Controller (2026);
- работает в указанном режиме подключения;
- не конфликтует с VISE или VODKA;
- прекращает подавать input при disconnect / focus loss / shutdown;
- корректно сообщает недоступные возможности;
- сохраняет совместимость с поддерживаемым VISE ABI и SDL runtime.

Успешная сборка не является доказательством работы controller backend или game output.

## 2. Уровни тестирования

| Test suite | Состояние | Что реально выполняется |
|---|---|---|
| Config unit tests | Реализованы | defaults, ranges, schema round-trip, migration, malformed input, canonical files |
| Shared C++ test runner | Реализован | case registration, assertions, exception handling, test summary |
| Game context unit tests | Реализованы | classifier priority, Unknown fallback, source flags and transition tracking |
| Game context runtime smoke test | Вручную проверен 2026-12-28 | GTA VI/VISE log подтверждает OnFoot и InVehicle; тест одной сессии, не CI |
| Normalizer / Mapper tests | План | Добавить вместе с реализацией соответствующих модулей |
| SDL / VISE Event Bus integration | План | Требуется SDL backend или VISE Event Bus/UI bridge |
| Game / camera integration | План | Требуется GTA VI и подтверждённые adapters |
| Hardware matrix | План | Требуется физический контроллер |

| Уровень | Что проверяет | Требуется GTA VI |
|---|---|---|
| Unit tests | Pure config, normalization, mapping, deadzone, filters, profile logic | Нет |
| Backend integration | SDL open/read/close, touchpads, sensors, paddles, rumble | Нет |
| VISE integration | Plugin lifecycle, event bridge, UI storage, capabilities | VISE runtime |
| Camera integration | Hook, LookInputBlock, camera delta | Да |
| Game output integration | Button/axis/paddle remap to a verified sink | Да |
| Release regression | Full supported matrix, reconnect, shutdown, performance | Да |

## 3. Unit tests

Общий C++ test runner и правила добавления тестов описаны в [tests/README.md](../tests/README.md).

### 3.0 Общая тестовая основа

Текущая реализация содержит:
- регистрацию тестов через `SCVI_TEST_CASE(name)`;
- нефатальные проверки `SCVI_CHECK`;
- числовую проверку `SCVI_CHECK_NEAR`;
- проверку исключений `SCVI_CHECK_THROWS`;
- единый runner, который сообщает имя каждого test case и возвращает ненулевой exit code при ошибках;
- CTest target `scvi_unit_tests`.

Сейчас исполняются config tests и pure unit tests для GameContext. Unit tests не вызывают VISE Native API. Отдельно выполнен ручной smoke test VISE GameContext adapter в GTA VI; он не автоматизирован и не входит в CI. Для Mapper, Normalizer, SDL, VISE Event Bus/runtime bridge и hardware test groups пока нет исполняемых автоматизированных integration tests.

Mapper и config должны собираться без SDL, VISE и GTA VI.

### 3.1 Config validation

Проверить:
- каждое enum value;
- неизвестное enum значение;
- пропущенные поля;
- значения null там, где ожидается number/bool/object;
- NaN и infinity после parser conversion;
- sensitivity ниже минимума и выше максимума;
- deadzone вне диапазона;
- haptic intensity вне 0..1;
- отрицательный duration;
- active_profile отсутствует;
- profile object пустой;
- неизвестная версия schema;
- повреждённый JSON;
- слишком большой payload;
- сохранение предыдущей рабочей конфигурации при ошибке.

Правило: malformed config не должен заменять последнюю действительную конфигурацию.

### 3.2 Touchpad D-pad

Тесты для 4-way и 8-way:
- центр всегда neutral;
- deadzone не выдаёт направление;
- ровно на границе сектора используется deterministic tie-break;
- небольшое движение по границе не вызывает rapid direction flicker;
- hysteresis удерживает сектор при малом обратном движении;
- click_required блокирует направления до touchpad click, если эта опция включена;
- touch release освобождает все активные directions;
- смена профиля сбрасывает направление.

Рекомендуемая геометрия:
- вычислить radius = sqrt(x*x + y*y) для координат, центрированных вокруг 0;
- если radius <= deadzone, вернуть neutral;
- angle = atan2(y, x);
- для 8-way разделить окружность на 8 секторов по 45 градусов;
- применить hysteresis к текущему сектору перед переключением.

Не использовать точные угловые пороги как скрытые константы. Вынести их в отдельные тестируемые функции.

### 3.3 Right touchpad mouse-look mapper

Проверить:
- первый sample после touch down не даёт delta;
- последующие samples дают правильный знак dx/dy;
- lift сбрасывает previous sample;
- повторный touch начинает новую последовательность;
- маленькие движения сохраняют fractional remainder;
- max step ограничивает скачки;
- sensitivity X/Y независимы;
- invert X/Y работает независимо;
- deadzone не создаёт дрожание у нуля;
- disconnect/focus loss/profile change очищает накопленные значения;
- некорректные NaN/Inf sample игнорируются;
- sample с устаревшим timestamp не применяется.

### 3.4 Gyro

Проверить:
- calibration получает ожидаемый bias на неподвижном controller fixture;
- слишком шумная calibration отклоняется;
- activation off полностью блокирует gyro output;
- always всегда разрешает gyro output;
- right pad gate включает gyro только при касании;
- modifier gate работает по rising/falling edge;
- while_aiming отключён, пока нет verified game state source;
- delta time корректно используется;
- deadzone и smoothing не меняют знак сигнала;
- max output ограничивает экстремальные sample;
- disconnect сбрасывает filter state.

### 3.5 Rear paddles

Проверить все четыре input отдельно:
- left_upper;
- left_lower;
- right_upper;
- right_lower.

Требования:
- один paddle не меняет другой;
- press mode выдаёт только один rising edge;
- hold mode остаётся active, пока физическая кнопка down;
- release всегда снимает удерживаемый logical action;
- disabled paddle никогда не генерирует action;
- action none не генерирует output;
- один и тот же logical action на нескольких paddle не теряет release;
- disconnect снимает все удерживаемые actions;
- modifier layer имеет deterministic priority, если он включён.

## 4. Backend hardware matrix

Провести следующие тесты на одном и том же firmware, затем повторить после firmware update, если update доступен.

| Connection | Steam Client | Что проверить |
|---|---|---|
| USB-C | Closed | Detect, buttons, pads, gyro, paddles, rumble |
| USB-C | Running | Доступность полей, remapping Steam Input, ownership |
| Puck 2.4 GHz | Closed | Latency, polling, reconnect, reports |
| Puck 2.4 GHz | Running | Latency, mapping changes, device access |
| Bluetooth | Closed | Detect, sensors, paddles, pressure |
| Bluetooth | Running | BLE behavior, device access, reconnect |

Для каждого test record:
- OS build;
- SDL version;
- VISE version and ABI;
- firmware version, если доступна;
- connection mode;
- Steam Client state;
- device name and identity;
- SDL touchpad count;
- fingers per touchpad;
- sensor availability and sample rate;
- paddle mapping;
- rumble support;
- errors;
- test date.

Не делать вывод о поддержке режима по одному успешному запуску. Повторить минимум 10 reconnect cycles для release candidate.

## 5. VISE plugin lifecycle

Проверить:
- plugin entry принимает корректный host;
- несовместимый ABI даёт понятную ошибку;
- host->size меньше нужного offset — optional feature отключается без чтения за границами table;
- отсутствующий Event Bus не вызывает crash;
- отсутствующая hooks capability не вызывает попытку register_hook;
- device absent не блокирует load;
- controller подключён после загрузки — plugin обнаруживает его;
- disconnect закрывает backend;
- reconnect открывает backend;
- Luau script reload не создаёт второй worker;
- plugin shutdown останавливает worker;
- hook shutdown не освобождает in-flight state;
- repeated init/shutdown не оставляет orphan subscription или tick.

## 6. Event Bus tests

Event names:
- steamcontroller:config;
- steamcontroller:status;
- steamcontroller:capabilities;
- steamcontroller:request_calibration;
- steamcontroller:profile_changed;
- steamcontroller:diagnostic.

Проверить:
- native принимает config event от Luau;
- Luau получает status от native;
- payload JSON корректно обрабатывает UTF-8;
- payload ровно на разрешённом лимите не переполняет buffer;
- payload выше VISE_EVENT_MAX_PAYLOAD_BYTES отклоняется до вызова emit;
- event name выше VISE_EVENT_MAX_NAME_BYTES отклоняется;
- callback копирует borrowed payload при необходимости;
- callback не хранит borrowed pointer после возврата;
- invalid JSON не ломает plugin;
- event callback не выполняет медленные операции;
- события не создают бесконечную цепочку echo.

ABI limits:
- VISE_EVENT_MAX_NAME_BYTES = 128;
- VISE_EVENT_MAX_PAYLOAD_BYTES = 32768.

## 7. Camera hook tests

Подробные технические условия и skeleton находятся в [GAME_INPUT_AND_CAMERA_HOOK.md](GAME_INPUT_AND_CAMERA_HOOK.md).

### Mandatory gates

Hook можно пытаться установить только когда:
- OS — Windows x64;
- VISE ABI >= 1.6;
- host table size включает register_hook / unregister_hook;
- capability hooks присутствует;
- target image matched;
- build fingerprint exact match;
- target RVA within image;
- expected prologue bytes match;
- detour exact signature has been established;
- target is not already hooked;
- VODKA Native Aim is disabled, если VODKA owns the same function.

### Negative tests

- unsupported game fingerprint;
- expected bytes mismatch;
- target outside image range;
- hook capability missing;
- ABI 1.5 or earlier;
- VISE_ERR_ALREADY_REGISTERED;
- VISE_ERR_UNAVAILABLE;
- VODKA Native Aim enabled;
- camera lock state;
- focus loss;
- pause;
- device disconnect;
- plugin shutdown during controller movement.

Expected behavior: hook не устанавливается или перестаёт влиять на камеру, status сообщает точную причину, игра не получает неограниченные stale deltas.

## 8. GameControlSink acceptance blocker

До release должны быть подтверждены игровые выходные действия:
- buttons A/B/X/Y;
- shoulders;
- D-pad;
- left/right axes;
- four independent paddles;
- pressed/released semantics;
- disconnect release behavior.

VISE Luau input API и SDL Gamepad API, рассмотренные в документации, являются input read paths. Они не доказывают, что arbitrary output frame можно подать игре как virtual controller.

Поэтому:
- не отмечать paddle remapping как complete, пока GameControlSink не доказан;
- не выдавать SendInput keyboard mappings за полный gamepad output;
- документировать выбранный output implementation и все dependency/driver requirements;
- тестировать его с VODKA workflow и обычным мышиным устройством;
- при невозможности обеспечить безопасный output выключить action mapping feature и явно сообщить это пользователю.

Это обязательный release gate, а не незначительное ограничение.

## 9. Performance tests

Измерять:
- controller poll interval;
- SDL getter latency;
- Mapper execution time;
- event bridge latency;
- mailbox queue depth / overflow;
- camera detour execution time;
- game frame-time before and after plugin load;
- memory allocations per second;
- CPU load during idle and active touchpad movement.

Требования:
- detour не выделяет память;
- detour не берёт mutex;
- no busy polling loop;
- debug telemetry rate-limited;
- не терять paddle edges;
- camera delta queue bounded;
- при overflow ограничить output и записать один diagnostic event, а не бесконечно логировать.

Определить numeric performance budget после измерений на target hardware. Не добавлять неподтверждённые абсолютные microsecond thresholds в release criteria.

## 10. Диагностика

Рекомендуемые поля status:
- plugin_loaded;
- plugin_version;
- vise_abi_major / vise_abi_minor;
- sdl_version;
- backend_initialized;
- backend_name;
- device_connected;
- device_name;
- device_identity;
- connection_hint;
- touchpad_count;
- gyro_available;
- accelerometer_available;
- paddle_mask;
- generic_rumble_available;
- trackpad_hd_haptics_available;
- grip_hd_haptics_available;
- capsense_available;
- camera_hook_state;
- camera_hook_error;
- game_output_backend;
- active_profile;
- last_backend_error.

Возможные camera_hook_state:
- unavailable;
- unsupported_build;
- missing_capability;
- prologue_mismatch;
- already_hooked;
- installed;
- removed;
- error.

Обычный режим:
- логировать connect/disconnect;
- логировать capability changes;
- логировать hook install/remove result;
- логировать config validation errors;
- логировать backend errors.

Не писать каждый poll sample и каждую touchpad координату в общий log. Подробную телеметрию включать только в debug mode и ограничивать частоту.

## 11. Проверка безопасности и надёжности

Проверить:
- ни один callback не пропускает C++ exception через C ABI;
- pointer/length views VISE копируются, если переживают callback;
- JSON parser ограничивает глубину и размер;
- numeric values проверяются на finite;
- все output values clamp;
- disconnect освобождает все logical held actions;
- profile switch очищает transient states;
- hook не читает невалидные memory regions;
- plugin не пишет в неподтверждённые game offsets;
- HID output не отправляется с guessed report IDs;
- SDL handles закрываются один раз;
- worker завершается до освобождения backend object;
- hook state живёт достаточно долго для in-flight detour.

## 12. Release checklist

### Build
- [ ] Windows x64 Release build проходит.
- [ ] Portable native unit tests проходят на Clang с ASan и UBSan.
- [ ] Все добавленные test cases зарегистрированы в общем runner и CTest.
- [ ] CMake использует pinned SDL version.
- [ ] VISE SDK version зафиксирована.
- [ ] DLL deployment проверен.
- [ ] CTest проходит.
- [ ] Warnings as errors проходят.
- [ ] Debug и Release конфигурации собираются.

### GitHub Actions

- CI checks out the VISE public SDK header at a fixed commit.
- CI builds the plugin and native tests on Windows x64.
- CI runs CTest before it stages or uploads the artifact.
- The `SteamControllerVI-windows-x64` artifact contains the `.asi` file, default configuration, schema and license notices.
- Artifact retention is 14 days.
- The manual cleanup workflow previews matching completed runs by default. Deletion requires `dry_run=false` and the exact confirmation `DELETE`.
- Cleanup modes are: all completed runs, failed runs, or completed runs created more than 24 hours ago.

### Device
- [ ] Connection modes, заявленные в release, пройдены.
- [ ] Buttons/sticks/triggers проверены.
- [ ] Four paddles проверены.
- [ ] Both touchpads проверены.
- [ ] Gyro / accelerometer проверены.
- [ ] Haptics claims совпадают с фактическим API.
- [ ] Reconnect работает.
- [ ] Steam Client open/closed behavior записан.

### Game
- [ ] GTA VI target build записан.
- [ ] Camera hook включается только на поддерживаемом build.
- [ ] VODKA Native Aim conflict handling проверен.
- [ ] GameControlSink output route подтверждён.
- [ ] No duplicate camera / input path.
- [ ] Pause/menu/focus transitions проверены.
- [ ] Shutdown и reload проверены.

### Docs and package
- [ ] README описывает только реально завершённые функции.
- [ ] Known limitations перечислены.
- [ ] SDL and VISE versions указаны.
- [ ] Install / uninstall шаги проверены.
- [ ] Logs and config backup locations описаны.
- [ ] Release artifacts подписаны/проверены согласно принятому workflow.

## 13. Известные ограничения до реализации

На дату проверки main native configuration foundation реализован. Текущее состояние остальных подсистем:
- SDL backend не реализован;
- Steam Controller device discovery не реализован;
- Mapper не реализован;
- camera hook не реализован;
- GameControlSink не выбран;
- Luau UI не реализован;
- VISE Event Bus bridge не реализован;
- schema v2 configuration, native parser, validation, serialization и v1 migration реализованы;
- config unit tests реализованы для defaults, validation, round-trip, migration и canonical files;
- haptics advanced backend не реализован;
- automated profile detection не реализован.

Не выдавать эти задачи за готовые функции.

## 14. Release notes template

~~~text
SteamControllerVI version: <version>
Date: <date>
VISE runtime / ABI: <version and ABI>
SDL: <version>
Supported GTA VI build fingerprint: <fingerprint>
Supported connection modes: <USB / Puck / Bluetooth>
Verified device firmware: <version>

Implemented:
- <feature>

Experimental:
- <feature>

Unavailable:
- <feature and reason>

Known issues:
- <issue>

Tested with Steam Client:
- <running / closed>

Game output backend:
- <implementation and version>
~~~

## 15. Official references

- [VISE ABI](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE Hooks](https://github.com/letilav0/VISE/blob/main/docs/hooks.md)
- [VISE UI Kit](https://github.com/letilav0/VISE/blob/main/docs/ui/kit.md)
- [VISE Modding Guide](https://github.com/letilav0/VISE/blob/main/docs/modding-guide.md)
- [SDL releases](https://github.com/libsdl-org/SDL/releases)
- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL sensors](https://wiki.libsdl.org/SDL3/CategorySensor)
- [Valve Steam Controller specifications](https://store.steampowered.com/hardware/steamcontroller)


## Game context tests and runtime smoke test

### Automated unit tests

The game-context unit tests run in the shared `scvi_unit_tests` executable. They verify mode precedence, explicit signal requirements, safe `Unknown` fallback and transition tracking. They do not load the VISE adapter and do not call GTA VI natives.

### Manual runtime smoke test — 2026-12-28

A user-provided VISE log from a GTA VI session showed:
- `source=available` and `player=valid`;
- `mode=OnFoot` with `on_foot=yes`;
- `mode=InVehicle` with `vehicle=yes`;
- script-tick rates of approximately 24.5–27.7 Hz in the supplied sample.

The sample also showed intermediate `Unknown` contexts. Their cause and duration were not established. Only `menu=closed` was observed; open-menu behavior was not tested.

This is a manual smoke test of the basic player/on-foot/vehicle read path. It does not verify all game builds, aiming, swimming, aircraft, weapon wheel, pause-menu detection, or controller profile switching. The exact GTA VI build fingerprint and VISE runtime/ABI were not recorded.

The log messages are sent through the VISE host logger. The plugin does not create a dedicated log file; the output destination is selected by VISE. See [Game context provider](GAME_CONTEXT.md).

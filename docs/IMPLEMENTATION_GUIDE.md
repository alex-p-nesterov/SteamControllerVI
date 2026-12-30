# SteamControllerVI — полное руководство по реализации

Дата технической проверки: 2026-12-27. Документ описывает архитектуру и технические контракты. Реальный статус и порядок работ указаны в [Roadmap разработки](ROADMAP.md). Структура и соглашения для тестов описаны в [tests/README.md](../tests/README.md).

## 1. Цель и границы проекта

SteamControllerVI — Windows x64 мод для GTA VI, загружаемый VISE. Он должен читать Steam Controller (2026), преобразовывать физические данные в игровые действия и предоставлять пользователю настройки в интерфейсе GTA VI.

Основные цели:
- читать стандартные кнопки, стики, триггеры и D-pad;
- читать оба тачпада с положением, состоянием касания и доступным значением pressure;
- поддерживать 4 задних grip/paddle кнопки независимо;
- читать гироскоп и акселерометр;
- управлять правым тачпадом как mouse-look через проверенный игровой camera hook;
- поддерживать левый тачпад как D-pad, цифровой radial menu или аналоговый stick;
- использовать gyro в выбранном режиме активации;
- хранить несколько профилей;
- использовать haptics, если доступный backend действительно поддерживает нужный эффект;
- безопасно отключать функции, которые не поддерживаются в текущей комбинации ОС, SDL, firmware и режима соединения.

Не входит в первую версию:
- изменение VODKA Launcher;
- обязательный патч vodka_continued;
- reverse engineering неизвестных HID output reports только ради формальной полноты;
- автоматическое переключение профилей по игровому контексту до проверки доступных native/game-state источников;
- обещание полного HD haptics через обычный SDL rumble API;
- обещание grip capacitive sensing через SDL 3.4.x.

## 2. Состояние исходного репозитория

`main` содержит native configuration foundation и минимальный VISE plugin lifecycle. В `feature/sdl3-input-backend` добавлен SDL 3.4.22 input backend и standalone probe. Это всё ещё не готовый мод: физическая матрица устройства, VISE runtime integration, Normalizer, Mapper, GameControlSink и camera integration остаются незавершёнными.

| Файл | Текущее содержимое | Следующая задача |
|---|---|---|
| CMakeLists.txt | Корневой CMake, C++20, pinned nlohmann/json 3.12.0 и SDL 3.4.22 static archive с SHA-256; опции plugin/tests/input probe | Проверять и обновлять dependency только вместе с regression tests |
| native/CMakeLists.txt | `scvi_input_backend` static library и условная сборка SteamControllerVI.asi | Подключить backend к безопасному plugin lifecycle, затем добавить Normalizer/Mapper |
| native/src/plugin.cpp | Минимальные init/shutdown, tick registration, log; SDL backend пока не стартует из VISE lifecycle | Добавить контролируемый backend owner и статус только после lifecycle tests |
| native/include/controller_config.hpp | Typed schema v2 model: global settings, named profiles, both touchpads, gyro, 4 paddles and haptics | Расширять только при подтверждённой необходимости Mapper/runtime |
| native/src/controller_config.cpp | Defaults, strict native validation, JSON parse/serialize and v1 → v2 migration | Keep model/parser tests in sync with any schema change |
| config/default.json | Canonical schema v2 default profile with four independent paddle bindings | Keep it aligned with config/schema.json and C++ model |
| luau/main.luau | Placeholder | Сделать UI Kit page и config persistence / event bridge |
| tests/unit/config/controller_config_tests.cpp | Config tests; `tests/unit/backend/input_values_tests.cpp` проверяет axis conversion и finite touch sample validation | Добавлять contract/SDL integration tests на соответствующих этапах |
| docs/ | Документация до этой работы отсутствовала | Добавлены файлы этого документационного набора |

Не менять файл только ради красивой архитектуры. Разбивать модули, когда появится функциональность и тесты.

## 3. Технологический стек и версии

### Обязательная платформа

- Windows 10/11 x64.
- Visual Studio 2022 с workload Desktop development with C++.
- MSVC toolset, поддерживающий C++20.
- CMake 3.24 или новее.
- VISE Developer SDK, согласованный с VISE runtime.
- SDL3 3.4.22 как рекомендуемая стабильная версия для новой реализации.

Steam Controller (2026) support вошёл в SDL начиная с ветки 3.4.10. SDL 3.4.22 — выбранный и закреплённый стабильный baseline на 2026-12-30. CMake собирает static SDL target из проверенного release archive.

SDL 3.6.0 API для CapSense не считать доступным в SDL 3.4.x. Проверять доступность по compile-time version и runtime capability, а не только по имени устройства.

### VISE ABI

В текущей документации VISE указан C ABI 1.10. В проекте используются разные пороги:
- ABI 1.0: log и tick registration, уже используются scaffold;
- ABI 1.3: bidirectional native/Luau Event Bus;
- ABI 1.6: function hooks, необходимые для Direct Camera Hook.

Рекомендуемая политика:
- собирать по актуальному VISE SDK;
- объявлять минимальный ABI, который реально требуется конкретной сборке;
- если Event Bus обязателен, минимальная версия проекта — ABI 1.3;
- hook использовать только если host ABI не ниже 1.6, размер host table включает нужные функции и capability hooks присутствует;
- если hook отсутствует, приложение не должно читать поле за границами host table и не должно пытаться вызывать функцию ABI 1.6.

Для варианта с необязательным Camera Hook можно объявить минимум ABI 1.3, а Direct Camera Hook включать только при ABI 1.6+. Если релиз не может работать без camera hook, минимальный ABI должен быть 1.6.

### SDL API: рекомендуемый baseline

| Функция | SDL 3.4.22 | Использование |
|---|---|---|
| Standard gamepad buttons / axes | Да | Кнопки, стики, триггеры |
| 4 standard paddle buttons | Да, enum SDL_GamepadButton | Четыре независимых paddles, после проверки фактической раскладки |
| Gamepad touchpads | Да | Чтение количества тачпадов, пальцев, x/y/pressure |
| Gyro / accelerometer | Да, если backend экспонирует датчик | Sensor API, включение сенсора и чтение samples |
| Generic rumble | Да, при поддержке устройства | Два стандартных rumble channel; не считать HD haptics |
| Per-trackpad HD haptics | Не обещается общим SDL rumble API | Нужен отдельный verified device backend |
| Grip / stick CapSense | Нет API в SDL 3.4.x | SDL CapSense API помечен как since 3.6.0 |
| Устройство в Steam Controller 2026 | Начиная с SDL 3.4.10 | Включить test для firmware, USB, Puck 2.4 GHz и Bluetooth |

Проверка hardware capability всегда runtime. Наличие API в заголовке не означает, что драйвер или конкретная связь предоставляет функцию.

## 4. Архитектура

Разделить обработку на пять независимых слоёв.

~~~text
Steam Controller 2026
       |
       v
InputBackend (SDL3 first, optional HID extension)
       |
       v
RawDeviceState
       |
       v
Normalizer + Calibration
       |
       v
Mapper + Profile
       |
       +------------------------+
       |                        |
       v                        v
CameraDeltaSink            GameControlSink
(VISE hook, optional)      (must be independently verified)
       |                        |
       v                        v
GTA VI LookInputBlock       GTA VI game input

Native Plugin <---- Event Bus ----> Luau UI
       |                                |
       +------ status/capabilities <----+
       +------ validated config --------+
~~~

### 4.1 InputBackend

Инкапсулирует SDL3, а позже — optional HID backend. Остальная программа не должна включать SDL типы.

Интерфейс backend должен отдавать нормализованные структуры:
- DeviceInfo: stable device path/instance ID, vendor/product metadata, connection state, connection type если он доступен, firmware string если он доступен;
- RawButtons: digital button states;
- RawAxes: left/right stick и triggers;
- RawTouchpad[2]: down, x, y, pressure, finger count;
- RawSensors: gyro rad/s, acceleration m/s²;
- RawCapabilities: отдельные bool для touchpads, pressure, gyro, accel, paddles, generic rumble, per-device effect, capsense;
- BackendStatus: ready/error/disconnected/unsupported.

Не сохранять SDL_Gamepad* после закрытия. Все device object pointers принадлежат backend и уничтожаются там.

### 4.2 Normalizer

Переводит разные физические схемы в одинаковые координаты.

Нормализованные значения:
- digital: false/true;
- stick/trigger: float;
- touchpad x/y: float в диапазоне 0..1, начало координат сверху слева по контракту SDL;
- pressure: float, диапазон нужно подтвердить тестом конкретного backend;
- gyro: rad/s по осям SDL;
- accel: m/s² по осям SDL.

В Normalizer выполняются:
- проверка конечности float (isfinite);
- ограничение значения в поддерживаемом диапазоне;
- компенсация осей и знаков, установленная калибровкой;
- отсечение повреждённых или устаревших sample;
- timestamp / age для данных;
- определение переходов down/up для touch.

### 4.3 Mapper

Mapper не должен знать, откуда получено значение. Он принимает NormalizedState + ControllerConfig + runtime context и возвращает OutputFrame.

Результат Mapper:
- цифровые game actions (pressed/released);
- axes;
- D-pad direction;
- camera dx/dy;
- requested haptic events;
- diagnostics (active profile, active layer, gyro enabled, feature unavailable).

Mapper работает без обращений к VISE native API, SDL API и game memory. Его можно тестировать как чистую C++ функцию.

### 4.4 Output adapters

Не смешивать вычисление input с внедрением в игру.

Минимальные интерфейсы:
- CameraDeltaSink::submit(dx, dy), для Direct Camera Hook mailbox;
- GameControlSink::submit(buttons, axes), для verified game-control output;
- HapticsSink::play(effect), для verified haptic transport.

Критически важно: публичный VISE C ABI документирует input reading helpers для Luau и hook API, но не документирует универсальный вызов, который превращает произвольный Mapper OutputFrame в виртуальный XInput controller. Поэтому GameControlSink является отдельной исследовательской задачей и блокером приёмки button/paddle remapping. Не писать код, который изображает virtual gamepad output без реального проверенного драйвера или API.

Не считать SDL API output-адаптером. SDL читает физический контроллер; он не превращает прочитанное состояние в gamepad для GTA VI автоматически.

### 4.5 VISE / Luau bridge

Native plugin отвечает за:
- SDL и polling;
- нормализацию;
- Mapper;
- camera hook;
- проверку config;
- публикацию статуса и capabilities.

Luau script отвечает за:
- настройки UI;
- profile selection;
- сохранение пользовательской конфигурации;
- миграцию сохранённых значений;
- отображение статуса backend и предупреждений.

Luau не должен опрашивать SDL, декодировать HID, делать высокочастотную фильтрацию gyro или управлять camera hook.

## 5. Потоки и обмен данными

Планируемые контексты:
1. VISE script tick thread — event callbacks, native events, config updates.
2. Controller worker — SDL device update, polling, Normalizer, Mapper.
3. Game thread — camera detour.
4. UI render/tick path — UI Kit script; не вызывать game natives из draw callbacks.

Правила:
- Никаких mutex, выделения памяти, файлового I/O, логирования или game natives внутри camera detour.
- Не выполнять SDL_PollEvent / SDL_PumpEvents на worker thread: SDL требует вызывать их в main/video thread. Для worker polling использовать SDL_UpdateGamepads(), который допускает вызов с любого потока, и thread-safe state APIs. Если проекту нужны SDL events, организовать их на корректном thread context.
- Обнаружение добавления/удаления устройств можно выполнять периодическим списком device IDs; частоту опроса выбрать после проверки SDL API и нагрузки.
- Device worker публикует immutable snapshot или lock-free latest-state object.
- Короткие цифровые переходы не должны теряться между частотой poll и game tick. Для pressed/released transitions использовать bounded queue или latched state с sequence number.
- Конфигурация копируется в immutable snapshot; worker не читает изменяемую Luau таблицу напрямую.
- Hook получает delta через atomic mailbox. В detour нет прямого указателя на SDL_Gamepad.

Предлагаемая частота worker polling — стартовая tuning величина, а не гарантия устройства: 125–250 Hz. Для wireless puck в спецификации Valve заявлен 4 ms polling interval; это не доказывает такую же частоту для Bluetooth или wired режима. Измерять фактическую частоту каждого режима.

## 6. Жизненный цикл plugin

### Init

1. Проверить host pointer и plugin info pointer.
2. Проверить abi_major, abi_minor, host->size.
3. Проверить наличие register_tick, unregister_tick и log.
4. Проверить Event Bus ABI 1.3 и необходимые offsets.
5. Если доступен ABI 1.6, проверить register_hook, unregister_hook и capability hooks.
6. Создать статический или process-lifetime PluginState.
7. Подписаться на steamcontroller:config.
8. Инициализировать controller backend или отложить его до worker startup.
9. Зарегистрировать tick callback.
10. Опубликовать steamcontroller:status и steamcontroller:capabilities.

Не завершать загрузку всего plugin только из-за отсутствия устройства. Устройство может быть подключено позже.

### Running

- Отслеживать подключение, отключение, suspend/resume и reconnect.
- При disconnect очистить все digital output states, camera delta mailbox и sensor calibration transient state.
- При смене профиля атомарно заменить активную конфигурацию.
- При открытом VISE menu/UI capture не подавать лишние game actions; проверить host->is_menu_open, когда API доступен.
- При потере фокуса / паузе / блокировке camera очистить накопленные delta.

### Shutdown

1. Остановить worker через atomic stop flag.
2. Разбудить worker, если он ожидает.
3. Дождаться worker join вне detour.
4. Отключить haptics и сбросить output state.
5. Удалить event subscription и tick registration.
6. Снять hook, если он ещё зарегистрирован.
7. Дождаться in-flight detour counter до освобождения состояния.
8. Не освобождать code/data, которые detour всё ещё может читать.

VISE сообщает, что модуль с зарегистрированным function hook остаётся загруженным до конца процесса. Это не отменяет необходимости поддерживать корректный lifetime всех используемых detour объектов.

## 7. Конфигурация: модель и defaults

Основной формат — JSON, schema version 2. Хранить несколько профилей по имени. JSON из config/default.json — исходный шаблон; пользовательские значения в runtime сохранять через VISE Luau storage либо отдельный plugin-owned config только после определения безопасного пути хранения.

Рекомендуемые верхнеуровневые поля:
- schema_version;
- active_profile;
- profiles;
- auto_profile_enabled;
- global_enabled;
- diagnostics_enabled.

Профиль:
- left_touchpad;
- right_touchpad;
- gyro;
- rear_paddles;
- haptics;
- modifiers / layers.

Полная структура, enum и migration описаны в [UI_AND_PROFILES.md](UI_AND_PROFILES.md).

### Базовые runtime ranges

Эти диапазоны являются ограничителями конфигурации и стартовыми настройками UI. Они не являются физическими спецификациями контроллера.

| Параметр | Рекомендуемый диапазон UI | Начальное значение |
|---|---:|---:|
| touchpad sensitivity | 0.1–5.0 | 1.0 |
| gyro sensitivity | 0.1–5.0 | 1.0 |
| radial deadzone | 0.00–0.40 | 0.08 |
| gyro deadzone | 0.00–0.20 | 0.02 |
| smoothing | 0.00–0.95 | 0.10 |
| acceleration | 0.00–2.00 | 0.00 |
| haptic intensity | 0.00–1.00 | 0.70 |
| camera max step | 0.1–100.0 mapper units | Tune on build |
| sensor calibration | 0.5–5.0 s | 1.0 s |

Validate all floats: reject NaN, infinity, negative values where not allowed, and unexpected enum strings. Clamp only user-tunable continuous values; reject malformed structure and report the field.

## 8. Сборка

Текущая конфигурация build:

~~~powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR="C:/path/to/VISE-SDK/include" -DSCVI_BUILD_INPUT_PROBE=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
~~~

Для SDL probe и тестов без VISE SDK:

~~~powershell
cmake -S . -B build -A x64 -DSCVI_BUILD_PLUGIN=OFF -DSCVI_BUILD_TESTS=ON -DSCVI_BUILD_INPUT_PROBE=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
~~~

CMake находит или загружает pinned nlohmann/json 3.12.0 и SDL 3.4.22 static archive с SHA-256 проверкой. Для offline build нужно установить точные CMake packages и задать `SCVI_FETCH_DEPENDENCIES=OFF`.

Ожидаемый output Visual Studio multi-config:
- `build/native/Release/SteamControllerVI.asi`;
- `build/tools/Release/scvi_input_probe.exe`.

SDL backend build использует `SDL3::SDL3-static`. Probe выводит compile-time и linked SDL versions. Он должен показывать 3.4.22.

Полная инструкция по запуску probe и hardware matrix находится в [SDL3_INPUT_POC.md](SDL3_INPUT_POC.md). Версию SDL нельзя обновлять без отдельного regression test.

## 9. Последовательность разработки

### Phase 0 — Native foundation and configuration (implemented)

- Создать C++20 typed configuration model и schema v2.
- Реализовать defaults, strict validation, JSON parse/serialize и schema v1 migration.
- Добавить JSON Schema и canonical default config.
- Создать общий C++ test runner, перевести config tests на его assertions и зарегистрировать suite в CTest.
- Запустить portable native tests под AddressSanitizer и UndefinedBehaviorSanitizer в CI.
- Закрепить nlohmann/json 3.12.0 и SHA-256 dependency verification.
- Сохранить минимальный VISE plugin lifecycle.

Exit criteria: config tests проходят на MSVC и Clang ASan/UBSan; schema, default JSON и C++ model согласованы. Этап выполнен в main. Build/load smoke test остаётся частью release validation.

### Phase 1 — Device discovery POC

**Код реализован на `feature/sdl3-input-backend`; аппаратная приёмка ожидает ручного запуска probe.**

- [x] Закрепить SDL 3.4.22 static dependency и SHA-256 в CMake.
- [x] Реализовать SDL Gamepad subsystem lifecycle и ручной `SDL_UpdateGamepads()`.
- [x] Перечислять SDL gamepads, открывать и закрывать выбранное устройство.
- [x] Собирать name, GUID, optional serial, path, VID/PID, mapping, instance ID и runtime capabilities.
- [x] Читать mapped buttons, axes, triggers, touchpads/fingers/pressure, available gyro/accelerometer.
- [x] Обрабатывать disconnect безопасным сбросом sample и закрытием handle.
- [x] Добавить standalone `scvi_input_probe` и unit tests для axis/touch conversion.
- [ ] Пройти USB-C / 2.4 GHz Puck / Bluetooth с реальным Steam Controller.
- [ ] Повторить все соединения с запущенным и закрытым Steam Client.
- [ ] Проверить физический порядок paddle и sensor/touchpad axes.
- [ ] Выполнить 10 reconnect cycles для каждого заявленного connection mode.

Exit criteria: hardware matrix passed and recorded. A successful CI build or SDL virtual gamepad test alone does not close this phase.

### Phase 2 — Normalized controller state

- Добавить RawDeviceState.
- Реализовать read для buttons, axes, touchpads, gyro, accel.
- Проверить 4 paddles по отдельности.
- Проверить touchpad number mapping и pressure range.
- Сохранить telemetry в диагностический лог с rate limit.
- Создать offline test fixtures.

Exit criteria: каждое поле state имеет проверенный диапазон, единицы измерения, источник и runtime capability flag.

### Phase 3 — Pure Mapper

- Реализовать D-pad 4/8 way.
- Реализовать radial deadzone и hysteresis.
- Реализовать analog left touchpad.
- Реализовать right touchpad relative delta.
- Добавить gyro filtering, calibration и activation gates.
- Добавить четыре независимых paddle binding.
- Добавить профили и layers.

Exit criteria: mapping tests не требуют игры и SDL; одинаковый input snapshot даёт одинаковый OutputFrame.

### Phase 4 — Game output proof

- Отдельно доказать game-control output для buttons/axes.
- Не предполагать, что SDL read API создаёт virtual output.
- Проверить доступные и документированные native input methods GTA VI для целевого build.
- Если native output не подходит, оценить отдельный virtual gamepad driver.
- Проверить отсутствие duplicate input.
- Реализовать fail-safe release всех удерживаемых кнопок при ошибке.

Exit criteria: A/B/X/Y, shoulder, D-pad, paddles и axes управляют игрой через выбранный проверенный sink; при отключении устройства все кнопки освобождаются.

### Phase 5 — Camera integration

- Проверить target game build fingerprint и prologue.
- Подтвердить точную сигнатуру LOOK_PULL и layout LookInputBlock.
- Проверить возможность VISE hook на build без VODKA Native Aim.
- Создать POC, который передаёт ограниченный dx/dy и не меняет остальную camera logic.
- Проверить конфликт с VODKA hook.
- Добавить fallback / отключение direct mode.

Exit criteria: camera movement работает, не двигает системный cursor, не меняет mouse input stream, не вызывает double movement и отключается при camera lock/focus loss.

### Phase 6 — Luau UI and profiles

- Реализовать UI Kit page.
- Восстановить config из storage.
- Мигрировать schema v1 в schema v2.
- Передавать config через Event Bus.
- Подписаться на status/capabilities/binding response.
- Добавить reset defaults и profile selection.
- Обновлять UI без частых event floods.

Exit criteria: конфигурация сохраняется, переживает reload, UI показывает реальные capabilities, C++ получает только валидный config.

### Phase 7 — Haptics and advanced features

- Сначала проверить generic rumble.
- Затем выяснить, доступны ли independent pad/grip LRA effects.
- Реализовать optional extension за интерфейсом HapticsSink.
- Не использовать неизвестные HID output report IDs без подтверждённого протокола и error handling.

Exit criteria: нет некорректного device output, интенсивность ограничивается, haptics отключается независимо от основного input.

### Phase 8 — Release

- Пройти всю матрицу Testing and Release.
- Зафиксировать поддерживаемые connection modes.
- Зафиксировать версии SDL и VISE.
- Подготовить release notes с Known limitations.
- Убедиться, что README не обещает незаконченные функции.

## 10. Диагностика

Нужны отдельные status fields:
- plugin_loaded;
- backend_initialized;
- device_connected;
- device_name;
- connection_hint;
- sdl_version;
- vise_abi;
- touchpad_count;
- gyro_available;
- accelerometer_available;
- paddle_mask;
- generic_rumble_available;
- capsense_available;
- camera_hook_state;
- camera_hook_error;
- game_output_backend;
- active_profile;
- last_backend_error.

Не писать каждый poll sample в лог. Использовать transition logs, sampling или debug mode. В обычном режиме логировать connection changes, capability changes, hook install/remove result, invalid config, backend errors.

## 11. Что считается поддержанным

Функцию можно объявить поддерживаемой, только когда:
1. API доступен в зафиксированной версии;
2. runtime capability сообщается true;
3. data/output проверены на реальном Steam Controller (2026);
4. проверены USB и заявленные wireless modes, если они заявлены;
5. протестированы reconnect и disconnect;
6. тест пройден при запущенном Steam client и без него;
7. поведение подтверждено в GTA VI, а не только в диагностической утилите.

Если хотя бы один пункт не выполнен, функция остаётся experimental или unavailable.

## 12. Ссылки

См. полный список ссылок в [индексе документации](README.md). Главные документы:
- [VISE ABI](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE Hooks](https://github.com/letilav0/VISE/blob/main/docs/hooks.md)
- [VISE UI Kit](https://github.com/letilav0/VISE/blob/main/docs/ui/kit.md)
- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL releases](https://github.com/libsdl-org/SDL/releases)
- [Valve Steam Controller specifications](https://store.steampowered.com/hardware/steamcontroller)

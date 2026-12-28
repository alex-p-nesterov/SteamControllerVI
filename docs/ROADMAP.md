# Roadmap разработки SteamControllerVI

Дата сверки с исходным кодом: 2026-12-28.

Этот документ задаёт порядок реализации. Статус отражает код в текущей ветке, а не проектные примеры или планы. Этап считается завершённым только после выполнения его критериев приёмки.

## Текущее состояние

**Статус: выполнено.** **Этап 0 — Native foundation и конфигурация**

В `main` реализованы:
- минимальный VISE plugin lifecycle на ABI 1.0;
- C++20 конфигурационная модель schema v2;
- defaults, строгая native validation, JSON parsing и serialization;
- миграция schema v1 → v2 в памяти;
- JSON Schema и канонический `config/default.json`;
- переиспользуемый C++ test runner с регистрацией test cases и assertion macros;
- config unit tests: defaults, validation, v2 round-trip, v1 migration и canonical files;
- CTest target и отдельный Linux CI job с AddressSanitizer и UndefinedBehaviorSanitizer;
- закреплённая зависимость nlohmann/json 3.12.0 с проверкой SHA-256.

Это не означает, что контроллер уже обнаруживается или управляет игрой.

**Не реализовано:** SDL3/HID backend, device discovery, normalized controller input, Mapper, GameControlSink, camera hook, Event Bus bridge, Luau UI и hardware integration. Game context provider реализован частично; runtime native access зависит от VISE capability.

### Тестовая инфраструктура

Основа уже добавлена в `tests/`:
- `test_support/test_framework.hpp` — лёгкий test runner без сторонней test framework dependency;
- `test_main.cpp` — единая точка запуска;
- `unit/config/controller_config_tests.cpp` — существующие config tests переведены на общий runner;
- `tests/CMakeLists.txt` — единый список test sources, CTest registration и опциональные sanitizers;
- `tests/README.md` — структура, правила и план тестов для будущих модулей.

CI выполняет Windows x64 build/plugin tests и отдельный Clang ASan/UBSan run для portable native tests. Реальные unit tests покрывают configuration module и чистую логику GameContext. SDL backend, VISE Event Bus/UI bridge, Mapper и остальные integration layers пока описаны как план. Базовое чтение GameContext вручную проверено отдельно.

### Game context foundation

**Статус: частично реализовано; базовое чтение игрового состояния проверено вручную в GTA VI.**

Добавлено:
- независимые `GameContext`, `GameMode` и `IGameContextProvider`;
- чистый классификатор с безопасным состоянием `Unknown`;
- VISE adapter с проверкой capability `natives`;
- чтение локального ped, состояния пешком и handle транспорта через Native Functions, проверенные в закреплённом SDK;
- чтение VISE menu/UI state без утверждения, что это GTA VI Pause Menu;
- журналирование изменений состояния и статуса provider;
- unit tests для приоритетов классификатора и отслеживания переходов.

**Результат ручной проверки в игре (2026-12-28):**
- VISE log показал `source=available` и `player=valid`;
- в игре наблюдались переходы в `OnFoot` и `InVehicle`;
- наблюдаемая частота script ticks в предоставленном фрагменте составляла примерно 24.5–27.7 Hz;
- между известными режимами встречались записи `Unknown`. Причина и длительность этих состояний пока не установлены;
- был виден только статус `menu=closed`. Проверка открытого VISE menu не выполнялась.

Это ручной smoke test одной игровой сессии. Build fingerprint, точная версия runtime и формальная повторяемость теста в записи не указаны. Результат не является доказательством работы на всех версиях GTA VI или VISE.

Ограничения:
- aiming, swimming, aircraft и weapon wheel пока не читаются;
- VISE menu/UI state не определяет GTA VI pause menu;
- короткие переходы в `Unknown` пока не фильтруются и не имеют установленной причины;
- переключение controller profiles ещё не подключено;
- unit tests не подтверждают runtime интеграцию, а ручной smoke test проверяет только базовое чтение player/on-foot/vehicle state.

**Следующие критерии приёмки:** повторить runtime-проверку на целевом build с фиксацией GTA VI build fingerprint и VISE runtime/ABI; проверить открытие и закрытие VISE menu; определить длительность и условия переходов в `Unknown`; повторить проверку после изменений provider. Не подключать переключение профилей до выполнения этих критериев.
## План этапов

### Этап 1 — Device discovery POC

**Работы**
- Подключить SDL3 3.4.22 к native target. Проверить runtime version.
- Инициализировать gamepad subsystem и перечислить устройства.
- Определить Steam Controller (2026) без жёсткой привязки только к VID/PID.
- Открыть устройство и получить name, identity, mapping и доступные capabilities.
- Проверить USB-C, Puck 2.4 GHz и Bluetooth.
- Проверить Steam Client running/closed, disconnect и reconnect.

**План тестирования**
- Unit: device selection logic получает список описаний устройств и выбирает допустимое устройство без SDL handle.
- Contract: fake backend проверяет open/update/close и обработку ошибок, когда появится `IInputBackend`.
- SDL integration: no-device, virtual gamepad, open failure, device removed и reconnect.
- Hardware: реальные USB-C, Puck 2.4 GHz и Bluetooth. Virtual gamepad не заменяет проверку Steam Controller.

**Критерии приёмки**
- Устройство обнаруживается и закрывается без утечек и зависаний.
- Reconnect работает.
- Для каждого режима подключения сохранён проверенный список capabilities.
- Отсутствие контроллера не мешает загрузке плагина.

### Этап 2 — Normalized controller state

**Работы**
- Реализовать backend read для кнопок, осей, триггеров и двух touchpads.
- Добавить gyro и accelerometer, если backend их предоставляет.
- Проверить четыре paddle независимо.
- Зафиксировать единицы, диапазоны, timestamps и capability flags.
- Добавить диагностические данные и offline fixtures.

**План тестирования**
- Unit: clamp/reject NaN/Inf, sign conversion, axis mapping, координаты touchpad, timestamps, stale samples и unit conversion.
- Fixtures: заранее записанные валидные и повреждённые snapshots.
- Contract: incomplete capabilities и disconnect не должны оставлять старые активные значения.
- Hardware: сравнить readings и physical controls на каждом connection mode.

**Критерии приёмки**
- Каждый сигнал имеет проверенный источник, единицы и диапазон.
- Недоступные поля явно помечаются как unavailable.
- Disconnect и stale samples не создают активный input.

### Этап 3 — Pure Mapper

**Работы**
- Реализовать нормализацию, deadzones и response curves.
- Реализовать D-pad 4/8 way, hysteresis и analog touchpad.
- Реализовать right touchpad relative mouse-look delta.
- Добавить gyro calibration, filtering и activation gates.
- Добавить четыре независимые paddle bindings, modifiers и profiles.

**План тестирования**
- Unit: D-pad sector boundaries, deadzone, hysteresis и touch release.
- Unit: mouse-look first sample, delta sign, fractional remainder, max step и reset.
- Unit: gyro bias, activation gates, filter stability и finite output.
- Unit: все четыре paddle отдельно, press/hold edge semantics, duplicate logical actions и release.
- Property/table tests: диапазоны входов и повторяемость OutputFrame.

**Критерии приёмки**
- Mapper не зависит от SDL, VISE или game memory.
- Unit tests покрывают transitions, boundaries, disconnect и profile changes.
- Один и тот же input snapshot и config дают одинаковый OutputFrame.

### Этап 4 — GameControlSink proof

**Работы**
- Найти и доказать поддерживаемый game input output path для GTA VI.
- Оценить документированные native API и, если нужно, virtual gamepad driver.
- Проверить buttons, axes, D-pad и четыре paddles.
- Реализовать release всех удерживаемых действий при ошибке и отключении.

**План тестирования**
- Unit/contract: fake sink проверяет mapped controls, button edges, axis bounds и release semantics.
- Failure injection: output failure, disconnect, focus loss и shutdown вызывают release-all.
- Game integration: реальные GTA VI controls проверяются только на поддерживаемом build fingerprint.

**Критерии приёмки**
- Все заявленные игровые controls работают через реальный проверенный sink.
- Нет duplicate input.
- Disconnect, focus loss и shutdown освобождают все удерживаемые controls.

**Блокер:** SDL и VISE input-reading API сами по себе не являются game output API. Не реализовывать фиктивный sink.

### Этап 5 — Camera integration

**Работы**
- Проверить GTA VI build fingerprint, target RVA и prologue.
- Подтвердить точную сигнатуру hook и layout LookInputBlock.
- Проверить VISE ABI 1.6+, размер host table и hook capability.
- Реализовать bounded camera delta mailbox и безопасный detour.
- Проверить конфликт с VODKA Native Aim и другие camera states.

**План тестирования**
- Unit: fingerprint/RVA/prologue validators проверяются на byte fixtures с совпадениями и несовпадениями.
- Unit/concurrency: camera mailbox bounds, overflow, clear и shutdown ordering.
- Contract: отсутствие hook capability и неподдерживаемый ABI безопасно отключают camera feature.
- Game integration: проверка реального detour выполняется только на точно поддерживаемом build.

**Критерии приёмки**
- Hook устанавливается только на подтверждённой версии игры.
- Нет double movement и изменения системного cursor.
- При camera lock, focus loss, pause и shutdown input безопасно отключается.

### Этап 6 — VISE Event Bus и Luau UI

**Работы**
- Реализовать native Event Bus bridge для config, status и capabilities.
- Реализовать UI Kit settings page.
- Добавить storage, profile selection, reset defaults и миграцию сохранённых настроек.
- Передавать в native только валидированную конфигурацию.
- Обрабатывать reload без дублирования worker или subscriptions.

**План тестирования**
- Unit: payload size, malformed JSON, schema validation и conversion errors.
- Contract: fake host проверяет subscribe/emit/unsubscribe, callbacks и optional function pointers.
- Lifetime tests: borrowed string views копируются до выхода из callback, исключения не проходят через C ABI.
- Integration: Luau storage reload, UI state и Event Bus проверяются в VISE runtime.

**Критерии приёмки**
- Настройки сохраняются после reload.
- UI показывает реальные runtime capabilities и ошибки.
- Native остаётся авторитетным уровнем проверки конфигурации.

### Этап 7 — Haptics и дополнительные функции

**Работы**
- Проверить generic rumble на реальном устройстве.
- Проверить доступность независимых pad/grip effects.
- Реализовать HapticsSink только для подтверждённого transport.
- Оставить неподдерживаемые функции выключенными с явным статусом.

**План тестирования**
- Unit: эффект, intensity и duration ограничиваются перед отправкой.
- Contract: fake sink проверяет feature gating и error paths.
- Hardware: generic rumble и device-specific effects проверяются отдельно на физическом устройстве.

**Критерии приёмки**
- Haptics не влияют на основной input path.
- Интенсивность и длительность ограничены.
- Не используются неизвестные HID output reports.

### Этап 8 — Release

**Работы**
- Пройти hardware matrix и integration tests.
- Проверить build, CTest, lifecycle, reconnect, focus loss и shutdown.
- Проверить VISE/SDL versions, package contents и install/uninstall.
- Обновить README, known limitations и release notes.

**План тестирования**
- На каждом pull request: Windows build, config/unit tests и portable ASan/UBSan tests.
- Перед release: full hardware matrix, VISE integration, camera integration и game output tests.
- Не помечать hardware или game tests как CI-passed, если они выполнялись вручную; хранить test record с OS, firmware, SDL, VISE ABI, mode и датой.

**Критерии приёмки**
- Все заявленные connection modes и функции подтверждены тестами.
- GameControlSink и camera integration прошли end-to-end проверки.
- Документация описывает только реально проверенные возможности.
- Release checklist в [TESTING_AND_RELEASE.md](TESTING_AND_RELEASE.md) выполнен.

## Тестовые gates

Текущий CI подтверждает компиляцию Windows plugin, выполнение config и GameContext unit tests, а также portable native tests под ASan/UBSan. Ручной smoke test GameContext в GTA VI/VISE выполнен отдельно и не является CI test. CI не подтверждает работу SDL, camera hook, GameControlSink или физического контроллера; другие VISE integration layers также требуют отдельных проверок.

Новые production modules должны добавлять unit/contract tests в том же commit. Integration и hardware tests добавляются, когда появляется реальная среда их запуска. Каждый test layer должен иметь отдельные критерии приёмки и точный отчёт о том, где он выполнялся.

## Правила изменения статуса

- Не отмечать этап выполненным только по факту наличия интерфейса или заглушки.
- Отделять compile-time API availability от runtime device capability.
- Не считать успешную сборку доказательством работы hardware или game integration.
- Если внешний API, game build или hardware ограничивает функцию, записать блокер и безопасный fallback.
- При изменении кода обновлять этот roadmap и связанные документы в том же commit.

# Roadmap разработки SteamControllerVI

Дата сверки с исходным кодом: 2026-12-30.

Этот документ задаёт порядок реализации. В нём отдельно указано, что уже есть в `main`, что добавлено в feature-ветке и что подтверждено только аппаратными испытаниями. Этап считается завершённым только после выполнения всех критериев приёмки.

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

В `main` на момент начала этой фазы оставались не реализованы SDL3 backend и все последующие этапы. В `feature/sdl3-input-backend` добавлены SDL 3.4.22 backend, модель состояния и standalone probe. Физическая проверка контроллера, Normalizer, Mapper, GameControlSink, camera hook, Event Bus bridge и Luau UI всё ещё не завершены.

### Тестовая инфраструктура

Основа уже добавлена в `tests/`:
- `test_support/test_framework.hpp` — лёгкий test runner без сторонней test framework dependency;
- `test_main.cpp` — единая точка запуска;
- `unit/config/controller_config_tests.cpp` — существующие config tests переведены на общий runner;
- `tests/CMakeLists.txt` — единый список test sources, CTest registration и опциональные sanitizers;
- `tests/README.md` — структура, правила и план тестов для будущих модулей.

CI выполняет Windows x64 build/plugin tests и отдельный Clang ASan/UBSan run для portable native tests. Unit tests покрывают configuration, pure axis/touch conversion и Steam Triton semantic decoding. Decoder tests проверяют точное определение семейства, QAM, оба клика тачпадов, касания стиков и Grip Sense, а также подавление generic aliases. Полный SDL adapter, физическая матрица контроллера, Normalizer, Mapper, VISE bridge и game output пока не имеют integration/hardware acceptance.

## План этапов

### Этап 1 — Device discovery POC

**Статус: код backend и probe реализованы в `feature/sdl3-input-backend`; физическая приёмка не завершена.**

**Реализовано в feature-ветке**
- SDL 3.4.22 подключён как закреплённая статическая CMake-зависимость с SHA-256.
- Реализован `Sdl3Backend`: initialize/shutdown, enumeration, open/close, capability probe и polling.
- Добавлена SDL-независимая модель `DeviceInfo`, `BackendCapabilities` и `ControllerSample`.
- Читаются стандартные кнопки, четыре независимых paddle enum, стики, триггеры, доступные пальцы двух тачпадов, pressure, gyro и accelerometer.
- Добавлена standalone-утилита `scvi_input_probe` для listing и живой диагностики.
- Добавлены unit tests для axis normalization, finite touch samples и Steam Triton semantic mapping.
- CI настроен собирать и публиковать отдельный Windows x64 probe artifact.

**Ограничения текущего POC**
- `scvi_input_probe` проверяет SDL mapping, а не удостоверяет личность устройства по жёсткой VID/PID allowlist.
- В SDL 3.4.22 нет public typed CapSense API, но backend декодирует mapped MISC3–MISC6 для Steam Triton в отдельные цифровые состояния касания стиков и Grip Sense. Raw capacitance не доступна.
- Вибрация только инспектируется по capability; команды rumble/HD haptics не отправляются.
- Backend пока не подключён к lifecycle VISE plugin и не передаёт команды в GTA VI.

**Оставшиеся работы**
- Выполнить hardware matrix: USB-C, Puck 2.4 GHz и Bluetooth.
- Повторить проверки при запущенном и закрытом Steam Client.
- Физически проверить соответствие кнопок, порядок paddle, оси, touchpad indices, sensor axes/units и pressure range.
- Проверить disconnect/reconnect минимум 10 раз для каждого connection mode.
- Записать версию Windows, SDL, firmware и фактические runtime capabilities.

**План тестирования**
- Unit: axis conversion, finite touch sample и Steam Triton VID/PID/semantic mapping/alias suppression проверки уже добавлены.
- Contract: fake backend проверяет open/update/close и обработку ошибок после выделения backend interface.
- SDL integration: no-device, virtual gamepad, open failure, device removed и reconnect — ещё не выполнены.
- Hardware: реальные USB-C, Puck 2.4 GHz и Bluetooth. Virtual gamepad не заменяет проверку Steam Controller.

**Критерии приёмки**
- [x] Backend может инициализировать SDL Gamepad subsystem и перечислить SDL gamepads.
- [x] Backend открывает и закрывает один выбранный handle.
- [x] Backend формирует runtime capabilities и samples для доступных SDL полей.
- [x] При disconnect output sample очищается и device handle закрывается.
- [ ] Устройство обнаруживается и закрывается на реальном Steam Controller во всех заявленных режимах.
- [ ] Reconnect проходит аппаратную проверку.
- [ ] Для каждого режима подключения сохранён и проверен список capabilities.
- [ ] Отсутствие контроллера не мешает загрузке VISE плагина.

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

CI на feature-ветке должен подтвердить компиляцию Windows plugin, SDL backend и standalone probe, выполнение unit tests и portable ASan/UBSan tests. Даже успешный CI не подтверждает работу VISE runtime, transport конкретного Steam Controller, camera hook, GameControlSink или физического контроллера.

Новые production modules должны добавлять unit/contract tests в том же commit. Integration и hardware tests добавляются, когда появляется реальная среда их запуска. Каждый test layer должен иметь отдельные критерии приёмки и точный отчёт о том, где он выполнялся.

## Правила изменения статуса

- Не отмечать этап выполненным только по факту наличия интерфейса или заглушки.
- Отделять compile-time API availability от runtime device capability.
- Не считать успешную сборку доказательством работы hardware или game integration.
- Если внешний API, game build или hardware ограничивает функцию, записать блокер и безопасный fallback.
- При изменении кода обновлять этот roadmap и связанные документы в том же commit.

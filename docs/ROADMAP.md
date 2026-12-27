# Roadmap разработки SteamControllerVI

Дата сверки с исходным кодом: 2026-12-27.

Этот документ задаёт порядок реализации. Статус отражает код в ветке `main`, а не проектные примеры или планы. Этап считается завершённым только после выполнения его критериев приёмки.

## Текущее состояние

<badge>Выполнено</badge> **Этап 0 — Native foundation и конфигурация**

В `main` реализованы:
- минимальный VISE plugin lifecycle на ABI 1.0;
- C++20 конфигурационная модель schema v2;
- defaults, строгая native validation, JSON parsing и serialization;
- миграция schema v1 → v2 в памяти;
- JSON Schema и канонический `config/default.json`;
- тесты defaults, validation, v2 round-trip, v1 migration и файлов схемы;
- закреплённая зависимость nlohmann/json 3.12.0 с проверкой SHA-256.

Это не означает, что контроллер уже обнаруживается или управляет игрой.

**Не реализовано:** SDL3/HID backend, device discovery, нормализованное состояние, Mapper, GameControlSink, camera hook, Event Bus bridge, Luau UI и hardware integration.

## План этапов

### Этап 1 — Device discovery POC

**Работы**
- Подключить SDL3 3.4.22 к native target. Проверить runtime version.
- Инициализировать gamepad subsystem и перечислить устройства.
- Определить Steam Controller (2026) без жёсткой привязки только к VID/PID.
- Открыть устройство и получить name, identity, mapping и доступные capabilities.
- Проверить USB-C, Puck 2.4 GHz и Bluetooth.
- Проверить Steam Client running/closed, disconnect и reconnect.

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

**Критерии приёмки**
- Все заявленные connection modes и функции подтверждены тестами.
- GameControlSink и camera integration прошли end-to-end проверки.
- Документация описывает только реально проверенные возможности.
- Release checklist в [TESTING_AND_RELEASE.md](TESTING_AND_RELEASE.md) выполнен.

## Правила изменения статуса

- Не отмечать этап выполненным только по факту наличия интерфейса или заглушки.
- Отделять compile-time API availability от runtime device capability.
- Не считать успешную сборку доказательством работы hardware или game integration.
- Если внешний API, game build или hardware ограничивает функцию, записать блокер и безопасный fallback.
- При изменении кода обновлять этот roadmap и связанные документы в том же commit.

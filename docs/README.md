# SteamControllerVI — документация

Эта папка содержит техническую спецификацию и план реализации SteamControllerVI — VISE native mod для Steam Controller (2026) в GTA VI.

## С чего начать

1. [Roadmap разработки](ROADMAP.md) — этапы, текущий статус и критерии приёмки.
2. [Полное руководство по реализации](IMPLEMENTATION_GUIDE.md) — архитектура, этапы разработки, зависимости, контракты модулей, настройки и порядок интеграции.
3. [Native implementation](NATIVE_IMPLEMENTATION.md) — C++ modules, worker lifecycle, Event Bus callbacks, configuration publication and CMake integration.
4. [Game context provider](GAME_CONTEXT.md) — normalized game modes, VISE native capability gating, diagnostics and current runtime limits.
5. [Backend устройства и SDL3](INPUT_BACKEND.md) — обнаружение контроллера, тачпады, кнопки, лепестки, gyro, сенсоры, haptics, ограничения SDL и пример кода.
6. [Mapper и алгоритмы](MAPPER_AND_ALGORITHMS.md) — normalized state, C++ models, deadzone, D-pad hysteresis, touchpad response, gyro and paddle state machine.
7. [Игровой ввод и hook камеры](GAME_INPUT_AND_CAMERA_HOOK.md) — VISE ABI, GTA VI LookInputBlock, точка LookPull, конфликт с VODKA и безопасное внедрение.
8. [Luau UI, конфигурация и профили](UI_AND_PROFILES.md) — VISE UI Kit, Event Bus, JSON schema, миграция, профили и пример скрипта.
9. [Тестирование и выпуск](TESTING_AND_RELEASE.md) — тест-план, чек-листы, критерии готовности, диагностика и выпуск.
10. [Native test suite](../tests/README.md) — test runner, правила и план unit/contract/integration/hardware tests.

## Статус документа

Документация описывает целевую реализацию. Она не означает, что все функции уже реализованы в исходном коде.

Ветка main содержит базовую конфигурационную основу. В feature/game-context-provider-logging дополнительно реализованы GameContextProvider, безопасная проверка VISE native capability, переходы состояний и диагностические логи. Ручная проверка в GTA VI от 2026-12-28 подтвердила базовое чтение состояний OnFoot и InVehicle через VISE в одной игровой сессии. Это не подтверждает поддержку всех game builds или дополнительных режимов; промежуточные Unknown states требуют дальнейшего наблюдения.
- CMake entry point и сборку C++20 plugin;
- минимальный VISE plugin lifecycle на ABI 1.0;
- typed configuration model v2 в native/include/controller_config.hpp;
- native JSON parser, strict validation, serializer и миграция schema v1 → v2;
- начальный config/default.json;
- reusable native test runner и config unit tests: defaults, validation, schema v2 round-trip, schema v1 migration и проверка canonical JSON/schema файлов;
- placeholder Luau script.

В репозитории реализованы typed configuration model v2, native validation, JSON parsing/serialization, миграция schema v1 → v2, config unit tests и GameContext unit tests. CMake использует nlohmann/json 3.12.0 с проверкой SHA-256. CI проверяет Windows plugin build и выполняет portable unit tests под Clang ASan/UBSan. Базовое чтение player/on-foot/vehicle state дополнительно проверено вручную в GTA VI/VISE. SDL3/HID backend, device discovery, Mapper, GameControlSink, camera hook, VISE Event Bus bridge и настройки UI пока не реализованы. Актуальные этапы и критерии приёмки приведены в [Roadmap](ROADMAP.md).

## Зафиксированная версия внешних API

Дата проверки документации: 2026-12-27.

| Компонент | Базовая версия | Примечание |
|---|---:|---|
| VISE C ABI | 1.10 в текущей документации VISE | Для hooks нужен ABI 1.6 или новее. Для native/Luau Event Bus нужен ABI 1.3 или новее. Проверять ABI установленного runtime. |
| SDL3 | 3.4.22 | Последний стабильный релиз на дату проверки. SDL 3.4.10 — минимальная версия, в которую вошла поддержка Steam Controller (2026). |
| C++ | C++20 | Уже используется проектом. |
| CMake | 3.24+ | Уже задано в корневом CMakeLists.txt. |
| Windows | x64 | Целевая платформа native .asi и VISE game hooks. |

SDL 3.4.x не содержит SDL CapSense API: соответствующие типы и функции помечены в SDL как доступные с 3.6.0. Не вызывать их в сборке SDL 3.4.x.

## Основные правила

- Не изменять VODKA Launcher.
- Не требовать патчей vodka_continued для базовой работы.
- Не предполагать, что VISE предоставляет сторонним плагинам свой внутренний экземпляр SDL.
- Не использовать SendInput как основной путь camera look.
- Не устанавливать второй hook на функцию, которую уже перехватил VODKA или другой плагин.
- Не объявлять HID feature поддерживаемой, пока она не проверена на реальном контроллере и в нужном режиме соединения.
- Если backend не может обеспечить функцию, показывать ограничение в статусе и безопасно отключать эту функцию.
- Не выполнять game natives из detour-функции hook. Detour не обязательно вызывается на script tick thread.
- Не хранить указатели на объект SDL_Gamepad после закрытия устройства.
- Не выгружать состояние, используемое hook, пока не закончились все вызовы detour.

## Источники

- [VISE ABI](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE Hooks](https://github.com/letilav0/VISE/blob/main/docs/hooks.md)
- [VISE UI Kit](https://github.com/letilav0/VISE/blob/main/docs/ui/kit.md)
- [VISE Modding Guide](https://github.com/letilav0/VISE/blob/main/docs/modding-guide.md)
- [VISE C ABI header](https://github.com/letilav0/VISE/blob/main/sdk/include/vise.h)
- [SDL releases](https://github.com/libsdl-org/SDL/releases)
- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [Steam Controller (2026) hardware specifications](https://store.steampowered.com/hardware/steamcontroller)
- [SDL Steam Controller (2026) support tracking issue](https://github.com/libsdl-org/SDL/issues/15471)
- [Linux Steam HID driver](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-steam.c)
- [VODKA private mouselook implementation](https://github.com/alex-p-nesterov/vodka_private/blob/main/crates/larp-hle/src/mouselook.rs)
- [VODKA continued mouselook implementation](https://github.com/alex-p-nesterov/vodka_continued/blob/main/crates/larp-hle/src/mouselook.rs)
- [SteamControllerVI source repository](https://github.com/alex-p-nesterov/SteamControllerVI)

Сведения о VISE и SDL меняются. Перед релизом сверить ABI, заголовки SDK и release notes с фактически установленными версиями.

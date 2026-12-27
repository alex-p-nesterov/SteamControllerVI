# Игровой ввод и интеграция камеры GTA VI

Дата проверки: 2026-12-27.

## 1. Назначение

Документ описывает подключение output Mapper к GTA VI через VISE. Это отдельная подсистема от SDL device input. SDL читает физический контроллер; он не внедряет произвольные кнопки в игру.

Основные правила:
- Direct Camera Hook используется только после проверки game build и функции.
- Не использовать Windows SendInput как основной путь для правого тачпада.
- Не ставить второй detour на функцию, которую уже перехватил VODKA или другой plugin.
- Не вызывать GTA natives внутри detour.
- Не освобождать память, которую может читать in-flight detour.
- Не считать наличие SDL gamepad API доказательством gamepad output API.

## 2. Что подтверждено и что пока неизвестно

Подтверждено:
- VISE ABI 1.6 добавляет function hook API и capability hooks.
- Hook работает на Windows x64 в matched game image.
- Hook указывается через target RVA относительно image base.
- VISE проверяет expected prologue bytes, если они переданы.
- Detour вызывается на потоке игры и вне fault guard VISE.
- На одну функцию нельзя поставить второй независимый hook, если VISE сообщает VISE_ERR_ALREADY_REGISTERED.
- VODKA private/continued используют отдельный controller delta path в camera handler вместо системного cursor injection.

Не подтверждено для каждого game build:
- точная C++ сигнатура LOOK_PULL;
- полный layout LookInputBlock;
- стабильность каждого offset;
- возможность прямого camera injection при каждом режиме VODKA;
- универсальная точка инъекции buttons/axes для остальных игровых действий.

Поэтому значения ниже — reference values одного проверенного build, а не универсальная GTA VI ABI.

## 3. VISE function hook API

Источники:
- [VISE Hooks](https://github.com/letilav0/VISE/blob/main/docs/hooks.md)
- [VISE ABI](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE public C ABI header](https://github.com/letilav0/VISE/blob/main/sdk/include/vise.h)

Hook API доступен с VISE ABI 1.6 и требует capability "hooks". Current public SDK header показывает ABI 1.10.

В header описан descriptor:

~~~cpp
typedef struct vise_hook_desc_v1 {
    uint32_t size;
    uint32_t flags;
    uint64_t target_rva;
    void* detour;
    void** original;
    const uint8_t* expected;
    uint32_t expected_len;
    uint32_t reserved;
} vise_hook_desc_v1;
~~~

Важные значения:
- VISE_HOOK_MAX_EXPECTED_BYTES = 32;
- flags = 0 в ABI 1.6;
- reserved = 0;
- expected_len = 0 или от 1 до 32;
- target_rva — RVA от base address matched game image;
- detour — указатель на callback с точной сигнатурой и calling convention функции игры;
- original — output pointer для trampoline original function.

Типичные ошибки:
| Код | Значение | Действие |
|---|---|---|
| VISE_ERR_INVALID_ARG | Некорректный descriptor, RVA вне image, target/detour не executable | Исправить descriptor и image calculation |
| VISE_ERR_NOT_FOUND | Prologue не соответствует expected bytes | Отключить hook для этого build; не обходить проверку |
| VISE_ERR_NOT_SUPPORTED | Capability отсутствует или VISE не может безопасно переместить инструкции | Fallback / feature unavailable |
| VISE_ERR_ALREADY_REGISTERED | Функция уже hooked другим plugin | Не ставить второй hook |
| VISE_ERR_OUT_OF_MEMORY | Нет свободного hook slot или executable memory | Отключить функцию и показать status |
| VISE_ERR_UNAVAILABLE | Временная ошибка установки/снятия | Ограниченный retry только когда это безопасно |

### ABI-safe проверка host API

Нельзя читать append-only поля host table, пока размер структуры не достиг соответствующего поля.

Пример принципа:

~~~cpp
#include <vise.h>
#include <cstddef>

bool has_abi_16_hook_api(const vise_host_api_v1* host)
{
    if (!host) {
        return false;
    }

    constexpr std::size_t required_size =
        offsetof(vise_host_api_v1, unregister_hook) +
        sizeof(host->unregister_hook);

    if (host->abi_major != VISE_ABI_MAJOR) {
        return false;
    }

    if (host->abi_minor < 6 || host->size < required_size) {
        return false;
    }

    return host->register_hook != nullptr &&
           host->unregister_hook != nullptr;
}
~~~

После проверки size/version отдельно вызвать query_capability("hooks"). Capability true не заменяет проверку размера и pointer fields.

Plugin info abi_minor должен отражать minimum ABI, который plugin действительно требует при старте. Если ABI 1.3 Event Bus обязателен, объявить 3. Если Direct Camera Hook обязателен, объявить 6. Если hook является optional feature, допускается minimum 3 при условии, что каждый ABI 1.6 field проверяется по host->size и minor до чтения.

## 4. Camera hook reference build

VODKA source reference:
- [vodka_private mouselook.rs](https://github.com/alex-p-nesterov/vodka_private/blob/main/crates/larp-hle/src/mouselook.rs)
- [vodka_continued mouselook.rs](https://github.com/alex-p-nesterov/vodka_continued/blob/main/crates/larp-hle/src/mouselook.rs)

Из исходников VODKA известен следующий reference target:

| Параметр | Reference value |
|---|---|
| Function name | LOOK_PULL |
| RVA | 0x00E4E3D0 |
| Expected prologue | 41 57 41 56 56 57 55 53 |
| Known game build fingerprint | b99f876b74d4a77f03af5f878223b27bd647b5c35a79d5decd9f716504239e93 |

Эти данные относятся только к указанному fingerprint и его проверенной версии. Не использовать их для другого build без дизассемблирования и повторного анализа.

Build fingerprint:
~~~text
b99f876b74d4a77f03af5f878223b27bd647b5c35a79d5decd9f716504239e93
~~~

### Проверка matched image через VISE

VISE ABI 1.2 добавляет target_image. Нужно проверить размер host table до чтения функции и затем сравнить build string с точным fingerprint.

~~~cpp
#include <vise.h>
#include <cstddef>
#include <cstring>

constexpr char kSupportedBuild[] =
    "b99f876b74d4a77f03af5f878223b27bd647b5c35a79d5decd9f716504239e93";

bool is_supported_game_image(const vise_host_api_v1* host)
{
    if (!host) {
        return false;
    }

    constexpr std::size_t required_size =
        offsetof(vise_host_api_v1, target_image) +
        sizeof(host->target_image);

    if (host->abi_major != VISE_ABI_MAJOR ||
        host->abi_minor < 2 ||
        host->size < required_size ||
        !host->target_image) {
        return false;
    }

    vise_target_image_info_v1 image{};
    image.size = sizeof(image);

    if (host->target_image(host->ctx, &image) != VISE_OK) {
        return false;
    }

    if (!image.build.data ||
        image.build.len != sizeof(kSupportedBuild) - 1) {
        return false;
    }

    if (std::memcmp(
            image.build.data,
            kSupportedBuild,
            image.build.len) != 0) {
        return false;
    }

    return image.image_size >= kLookPullRva + sizeof(kLookPullPrologue);
}
~~~

Этот пример проверяет identity и границу RVA. Перед register_hook дополнительно проверить, что все ожидаемые bytes соответствуют function prologue. Не считать fingerprint заменой expected byte check.

Перед установкой hook:
1. Получить target_image через VISE.
2. Убедиться, что VISE вернул matched image.
3. Сравнить build string с поддерживаемым fingerprint.
4. Убедиться, что RVA находится внутри image.
5. Считать prologue и сверить все ожидаемые bytes.
6. Проверить capability hooks.
7. Проверить, что function ещё не hooked.
8. Убедиться, что точная signature детерминирована.
9. Только после этого вызвать register_hook.

Ни один из этих шагов не заменяет другой. Fingerprint совпадает — но prologue изменён: не устанавливать hook. Prologue совпадает — но неизвестен build: не считать это достаточной проверкой.

## 5. LookInputBlock reference layout

В VODKA reference implementation есть работа с camera input block. Известные offsets:

| Offset | Назначение в reference | Замечание |
|---:|---|---|
| +0x00 | heading offset | float в конкретном layout |
| +0x04 | pitch offset | float в конкретном layout |
| +0x30 | zoom scale field | Проверить тип и semantics |
| +0x34 | zoom scale field | Проверить тип и camera state |
| +0x8C | freshness/state field | Не менять без точного понимания |
| +0x90 | freshness/state field | Не менять без точного понимания |
| +0x94 | freshness/state field | Не менять без точного понимания |
| +0x34C | camera lock/state-related field | Используется как часть проверки состояния |

Это не публичный API Rockstar и не стабильный контракт VISE. Нельзя копировать offsets в код без:
- совпадающего target build;
- точного анализа структуры;
- проверки data type;
- проверки alignment;
- проверки read/write access;
- проверки поведения в разных camera modes.

Лучший вариант — описать найденную структуру как build-specific struct с static_assert по offsets и хранить её в отдельном файле layout, привязанном к fingerprint. Не делать один universal LookInputBlock.

## 6. Как устроен VODKA controller camera delta

В VODKA private источник содержит отдельный CONTROLLER_DELTA, независимый от обычного RAW_DELTA мыши.

Путь:
1. Mapper вычисляет относительные dx/dy.
2. Код VODKA вызывает add_controller_delta(dx, dy).
3. Mailbox хранит controller delta отдельно от настоящего мышиного raw delta.
4. Camera function LOOK_PULL вызывает оригинальный путь.
5. Post-original camera handler применяет controller delta к LookInputBlock, используя проверенные offsets.
6. Controller delta сбрасывается при camera lock/focus loss/переходе состояния.

Практический вывод для SteamControllerVI:
- не перемещать системный cursor;
- не смешивать правый pad с реальным Raw Input мыши;
- использовать отдельную mailbox;
- сначала исследовать один camera mode;
- всегда сбрасывать mailbox при блокировке камеры и disconnect.

Нельзя считать, что SteamControllerVI может напрямую вызвать Rust функцию VODKA add_controller_delta. Это внутренний символ VODKA, а не гарантированный публичный API.

## 7. Конфликт с VODKA Native Aim

VODKA continued использует hook на LOOK_PULL в режиме Native Aim при включённой конфигурации aim.native и подходящем build fingerprint.

Следствие: VISE hook на той же функции может вернуть VISE_ERR_ALREADY_REGISTERED или не пройти prologue validation, если другой hook уже изменил код функции.

Разрешённая стратегия без изменения vodka_continued:

| Состояние VODKA | Действие SteamControllerVI |
|---|---|
| Native Aim отключён, оригинальный prologue совпадает, build поддержан | Разрешить POC Direct Camera Hook |
| Native Aim включён | Не устанавливать второй hook; выключить Direct Camera Hook |
| Неизвестный build | Не устанавливать hook |
| Expected bytes mismatch | Не обходить проверку; выключить feature |
| VISE hook capability отсутствует | Feature unavailable |
| VISE_ERR_ALREADY_REGISTERED | Зафиксировать hook conflict и отключить Direct Camera Hook |

Для первой версии не обещать automatic hook chaining. Наличие detour у другого plugin не означает, что безопасно можно встроиться в его trampoline.

Опциональная будущая кооперативная интеграция — публичный API в VODKA для подачи controller delta. Это потребует изменения VODKA и не входит в текущие требования проекта.

## 8. Сигнатура detour: не выдумывать

VISE требует точную сигнатуру и calling convention исходной функции. Из одного RVA или prologue нельзя вывести типы аргументов.

В VODKA handler анализирует register state и получает pointer на LookInputBlock в RCX. Это полезная reverse engineering подсказка, но не полный C++ prototype.

Следующий фрагмент — только форма этапа. Он намеренно не является компилируемым detour:

~~~cpp
// PLACEHOLDER ONLY.
// Replace with the exact prototype established from disassembly.
// Do not guess parameter count, register use, return type or calling convention.
//
// using LookPullFn = ReturnType (GAME_CALL *)(ExactArgs...);
//
// ReturnType GAME_CALL look_pull_detour(ExactArgs... args)
// {
//     auto original = g_look_pull_original;
//     if (!original) {
//         // Fail closed; exact return behaviour must be known.
//     }
//
//     const ReturnType result = original(args...);
//
//     // Use only the build-verified LookInputBlock layout.
//     // Consume a bounded controller-delta mailbox.
//     // Do not call VISE natives, allocate, lock, log or throw here.
//
//     return result;
// }
~~~

Этап reverse engineering:
1. Получить function disassembly для поддерживаемого build.
2. Определить полный argument register/stack layout.
3. Определить return type.
4. Проверить prologue и stack alignment.
5. Проследить место передачи LookInputBlock.
6. Сравнить с VODKA handler.
7. Подтвердить signature на debugger без изменения game state.
8. Сначала поставить test detour, который вызывает original ровно один раз и ничего не изменяет.
9. После стабильного теста добавить mailbox.
10. Проверить release / focus / pause / camera lock.

## 9. Delta mailbox

Detour выполняется на игровом потоке. Он должен работать быстро и без блокировки. Предлагается передавать дельту как fixed-point integer в atomic mailbox.

Пример простой mailbox:

~~~cpp
#include <atomic>
#include <cstdint>
#include <algorithm>
#include <cmath>

class CameraDeltaMailbox {
public:
    static constexpr float kScale = 65536.0F;

    void submit(float dx, float dy) noexcept
    {
        if (!std::isfinite(dx) || !std::isfinite(dy)) {
            return;
        }

        dx = std::clamp(dx, -64.0F, 64.0F);
        dy = std::clamp(dy, -64.0F, 64.0F);

        x_.fetch_add(
            static_cast<std::int32_t>(dx * kScale),
            std::memory_order_relaxed);

        y_.fetch_add(
            static_cast<std::int32_t>(dy * kScale),
            std::memory_order_relaxed);
    }

    void consume(float& dx, float& dy) noexcept
    {
        const auto x = x_.exchange(0, std::memory_order_acq_rel);
        const auto y = y_.exchange(0, std::memory_order_acq_rel);

        dx = static_cast<float>(x) / kScale;
        dy = static_cast<float>(y) / kScale;
    }

    void clear() noexcept
    {
        x_.store(0, std::memory_order_release);
        y_.store(0, std::memory_order_release);
    }

private:
    std::atomic<std::int32_t> x_{0};
    std::atomic<std::int32_t> y_{0};
};
~~~

Ограничения примера:
- это минимальная mailbox, а не полная защита от переполнения при патологической частоте submit;
- реальный implementation должен ограничивать суммарный накопленный delta, а не только каждое событие;
- producer и consumer semantics должны быть документированы;
- если нужен один coherent dx/dy pair, использовать sequence-based snapshot или bounded SPSC queue;
- не добавлять mutex в detour;
- проверять finite values до преобразования в fixed-point;
- сбрасывать очередь при focus loss, disconnect, pause и camera lock.

## 10. Установка hook: skeleton

Этот пример показывает descriptor, но detour function намеренно не определена, поскольку её signature зависит от game disassembly.

~~~cpp
#include <vise.h>
#include <cstdint>

constexpr std::uint64_t kLookPullRva = 0x00E4E3D0ULL;
constexpr std::uint8_t kLookPullPrologue[] = {
    0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53
};

// Must be implemented only after the exact game function prototype is proven.
extern void* g_verified_look_pull_detour;

vise_status_t install_camera_hook(
    const vise_host_api_v1* host,
    vise_handle_t* out_handle,
    void** out_original)
{
    if (!host || !out_handle || !out_original) {
        return VISE_ERR_INVALID_ARG;
    }

    constexpr std::size_t required_size =
        offsetof(vise_host_api_v1, unregister_hook) +
        sizeof(host->unregister_hook);

    if (host->abi_major != VISE_ABI_MAJOR ||
        host->abi_minor < 6 ||
        host->size < required_size ||
        !host->register_hook ||
        !host->unregister_hook ||
        !host->query_capability) {
        return VISE_ERR_NOT_SUPPORTED;
    }

    vise_str_view_t capability{"hooks", 5};
    int32_t available = 0;

    const auto query_status =
        host->query_capability(host->ctx, capability, &available);

    if (query_status != VISE_OK || available == 0) {
        return VISE_ERR_NOT_SUPPORTED;
    }

    vise_hook_desc_v1 desc{};
    desc.size = sizeof(desc);
    desc.flags = 0;
    desc.target_rva = kLookPullRva;
    desc.detour = g_verified_look_pull_detour;
    desc.original = out_original;
    desc.expected = kLookPullPrologue;
    desc.expected_len = sizeof(kLookPullPrologue);
    desc.reserved = 0;

    return host->register_hook(host->ctx, &desc, out_handle);
}
~~~

Before calling this function, caller must compare the matched image build string and confirm the RVA is inside the current image. This code is not sufficient by itself to validate the game build.

The placeholder detour pointer must never be null in production. A real detour must be compiled with the exact proven prototype.

## 11. Detour rules

Inside detour:
- call original exactly once, unless analysis proves a different contract;
- use only immutable/atomic state prepared outside detour;
- no memory allocation;
- no mutex or blocking wait;
- no logging;
- no filesystem;
- no SDL calls;
- no game natives;
- no Luau calls;
- no VISE event emission;
- no exceptions across the game ABI;
- no pointer dereference unless address and object layout are verified;
- clamp every delta;
- fail closed if original or mailbox is unavailable.

Do not rely on VISE fault guard. Documentation explicitly says detour executes outside the host fault guard. A bad pointer or wrong function prototype can crash the process.

## 12. Focus, game state and reset conditions

Clear camera delta mailbox when:
- controller disconnects;
- VISE plugin enters shutdown;
- window loses focus;
- game pauses;
- VISE overlay captures input;
- camera is locked by game state;
- player enters a mode where camera look must not be changed;
- active profile disables right pad look;
- direct hook is removed.

A stale delta must never be applied after a menu closes or a camera mode changes.

Menu detection:
- VISE ABI includes is_menu_open in ABI 1.2.
- Check host table size before reading it.
- Treat error from is_menu_open as unknown; safe fallback is clear/ignore camera delta.

Game pause / lock state needs a verified build-specific source. Do not invent native names or hashes. Until verified, direct hook should use only conditions that can be safely observed and should default off when state is ambiguous.

## 13. Other game controls: GameControlSink is a separate blocker

The project needs a verified output route for buttons and sticks. Public APIs found in VISE documents are not a generic virtual gamepad writer.

Do not confuse:
- SDL_GetGamepadButton / SDL_GetGamepadAxis — physical input read;
- SDL touchpad/sensor getters — physical input read;
- vise.input.pad_is_down / pad_axis — gamepad read in Luau;
- VISE function hook — code detour API, not virtual gamepad output.

Potential routes to investigate:
1. A documented GTA VI / VISE native input injection API, if available for the target build.
2. A supported virtual gamepad driver, with clear installation and security requirements.
3. An approved integration API exposed by another loaded component.
4. A separate verified keyboard/mouse mapping backend for actions that are valid as keyboard/mouse.

Do not choose a route until it is tested end-to-end. Any chosen sink must support held/released edge semantics and send a release for every held button on disconnect, failure, pause or shutdown.

The right touchpad camera path and standard action output are separate deliverables. Camera support does not prove full paddle/action remapping is complete.

## 14. Why SendInput is not the primary camera route

SendInput emits operating-system mouse or keyboard events. It does not update GTA VI camera state directly. It can:
- interfere with real mouse input;
- affect menus and desktop focus;
- make controller delta indistinguishable from user mouse input;
- create conflicts with VODKA Mouse Aim or other cursor/raw-input consumers;
- behave differently when the cursor is captured or hidden.

For these reasons, Direct Camera Hook is preferred only when it is safe and the target build is verified. If hook is unavailable, the feature should be disabled or a separate verified fallback should be chosen. Do not silently inject mouse movement when a hook fails.

## 15. Camera test plan

### Stage A: passive validation
- Verify game fingerprint.
- Verify RVA and prologue.
- Disassemble exact function.
- Verify signature.
- Verify LookInputBlock fields.
- Confirm VISE hook capability.
- Confirm no active VODKA Native Aim hook.

### Stage B: no-op detour
- Install hook.
- Call original exactly once.
- Do not change any camera input.
- Compare behavior with baseline.
- Test gameplay, menu, pause, driving, aiming and camera transitions.
- Verify no crashes and no noticeable frame-time change.

### Stage C: bounded delta
- Submit small fixed delta from test command.
- Confirm camera reacts in expected direction.
- Verify delta is consumed once.
- Verify no cursor movement.
- Verify no change to physical mouse delta.
- Test max step and queue reset.

### Stage D: real touchpad
- Connect SDL backend.
- Verify right touchpad delta.
- Confirm no camera motion on first touch sample.
- Confirm lift/re-touch resets previous coordinate.
- Verify slow precision and fast movement.
- Verify focus / pause / disconnect reset.

### Stage E: VODKA compatibility
- VODKA Native Aim off: test direct hook if original bytes match.
- VODKA Native Aim on: confirm SteamControllerVI refuses to install hook.
- Simulate another plugin owning the hook: confirm safe fallback.
- Unsupported game build: confirm no hook attempt.

## 16. References

- [VISE hooks documentation](https://github.com/letilav0/VISE/blob/main/docs/hooks.md)
- [VISE ABI reference](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE header](https://github.com/letilav0/VISE/blob/main/sdk/include/vise.h)
- [VODKA private mouselook.rs](https://github.com/alex-p-nesterov/vodka_private/blob/main/crates/larp-hle/src/mouselook.rs)
- [VODKA continued mouselook.rs](https://github.com/alex-p-nesterov/vodka_continued/blob/main/crates/larp-hle/src/mouselook.rs)
- [SteamControllerVI config header](https://github.com/alex-p-nesterov/SteamControllerVI/blob/main/native/include/controller_config.hpp)

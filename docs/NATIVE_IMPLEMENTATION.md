# Native implementation: модули, потоки и VISE C ABI

Дата документа: 2026-12-27.

## 1. Цель

Этот документ описывает C++ архитектуру и безопасный порядок интеграции. Раздел Game context provider отражает реализованный код в текущей feature branch. Остальные примеры и модули остаются проектными контрактами, пока Roadmap не отмечает их как реализованные.

Native plugin должен владеть:
- SDL subsystem и открытым SDL_Gamepad;
- polling worker;
- normalized input state;
- calibration;
- Mapper;
- immutable config snapshot;
- VISE Event Bus subscriptions;
- optional camera hook;
- output state reset.

Luau не должен владеть native handles или hardware lifecycle.

## 2. Предлагаемая структура native/

Сохранять текущие пути, добавляя директории по мере внедрения функций:

~~~text
native/
  CMakeLists.txt
  include/
    plugin_state.hpp
    controller_config.hpp
    controller_state.hpp
    backend/
      input_backend.hpp
      backend_capabilities.hpp
      sdl3_backend.hpp
    mapper/
      mapper.hpp
      mapper_state.hpp
      response_curve.hpp
    output/
      output_frame.hpp
      game_control_sink.hpp
      camera_delta_mailbox.hpp
      camera_hook.hpp
      haptics_sink.hpp
    config/
      config_validation.hpp
      config_migration.hpp
    vise/
      vise_bridge.hpp
  src/
    plugin.cpp
    plugin_state.cpp
    controller_config.cpp
    config/
      config_validation.cpp
      config_migration.cpp
    backend/
      sdl3_backend.cpp
    mapper/
      mapper.cpp
      response_curve.cpp
    output/
      camera_hook.cpp
      game_control_sink.cpp
      haptics_sink.cpp
    vise/
      vise_bridge.cpp
~~~

Создавать только те файлы, для которых есть конкретная реализация. Не добавлять пустые placeholders ради предполагаемой структуры.

## 3. Контракты модулей

### InputBackend

Предлагаемый интерфейс:

~~~cpp
class IInputBackend {
public:
    virtual ~IInputBackend() = default;

    virtual bool initialize() = 0;
    virtual void shutdown() noexcept = 0;
    virtual bool open_default_controller() = 0;
    virtual void close_controller() noexcept = 0;
    virtual bool update(NormalizedInputState& out) = 0;
    virtual BackendCapabilities capabilities() const noexcept = 0;
    virtual BackendStatus status() const noexcept = 0;
};
~~~

Текущая SDL implementation может владеть SDL_Gamepad*, SDL subsystem reference count и выбранным instance ID.

Интерфейс не должен выдавать SDL_Gamepad* наружу. Это предотвращает использование закрытого handle из Mapper или output modules.

### Mapper

~~~cpp
class Mapper {
public:
    OutputFrame update(
        const NormalizedInputState& input,
        const ControllerProfile& profile,
        const RuntimeContext& context,
        float dt_seconds);

    void reset() noexcept;
};
~~~

Mapper должен быть детерминированным и тестироваться отдельно. Он не должен читать время самостоятельно — передавать dt/timestamp аргументом.

### GameControlSink

~~~cpp
class IGameControlSink {
public:
    virtual ~IGameControlSink() = default;
    virtual bool submit(const OutputFrame& frame) noexcept = 0;
    virtual void release_all() noexcept = 0;
    virtual OutputBackendStatus status() const noexcept = 0;
};
~~~

Интерфейс является контрактом. Реализация должна быть выбрана только после end-to-end доказательства. VISE read input API и SDL read API не являются output implementation.

### CameraDeltaSink

~~~cpp
class ICameraDeltaSink {
public:
    virtual ~ICameraDeltaSink() = default;
    virtual bool available() const noexcept = 0;
    virtual void submit(float dx, float dy) noexcept = 0;
    virtual void clear() noexcept = 0;
};
~~~

В текущем design это может быть atomic mailbox, которую consumes build-specific camera detour. Если hook недоступен, available() возвращает false.

## 4. PluginState

Все владельцы и handles должны быть собраны в одном lifecycle object.

~~~cpp
struct PluginState {
    const vise_host_api_v1* host = nullptr;

    vise_handle_t tick_handle{};
    vise_handle_t config_subscription{};
    vise_handle_t status_subscription{};
    vise_handle_t camera_hook_handle{};

    std::atomic<bool> stopping{false};

    // Config publication is outside camera detour.
    std::atomic<std::shared_ptr<const ControllerConfig>> config;

    // Backend, mapper, and output sinks are owned by this state.
    // Their exact types are selected as implementation proceeds.

    std::atomic<std::uint32_t> active_detours{0};
};
~~~

C++20 предоставляет atomic shared_ptr specialization. Не использовать atomic shared_ptr в detour: там должен быть подготовлен прямой pointer на process-lifetime state или простой atomic mailbox. Detour не должен делать reference-count traffic.

Если VISE hook может вызывать detour после plugin shutdown, memory, которую читает detour, должна иметь process lifetime. Не освобождать PluginState, пока hook физически установлен или in-flight callback не закончился.

## 5. ABI version and host table size

Текущий scaffold использует только ABI 1.0:
- log;
- register_tick;
- unregister_tick.

Event Bus требует ABI 1.3. Hooks требуют ABI 1.6.

Для каждого optional group:
1. Проверить abi_major.
2. Проверить abi_minor.
3. Проверить host->size до чтения append-only field.
4. Проверить function pointer не null.
5. Если доступна query_capability, проверить нужную capability.
6. При отсутствии функции отключить только соответствующую feature, если plugin может работать без неё.

Не делать cast host table на более крупную struct и не читать поля вслепую.

## 6. String view helper

VISE использует borrowed string view. Указатель не завершается нулём автоматически.

~~~cpp
#include <vise.h>
#include <cstddef>
#include <cstring>

vise_str_view_t view_of(const char* text) noexcept
{
    if (!text) {
        return {nullptr, 0};
    }

    return {text, std::strlen(text)};
}
~~~

Правила:
- передать точный length;
- не считать data null-terminated;
- не хранить data после срока жизни callback;
- payload копировать в std::string, если parsing/processing продолжается после callback;
- не использовать std::string::c_str length вместо view.len, когда в string могут быть embedded NUL.

## 7. Event Bus subscription

Native ABI Event Bus добавлен в ABI 1.3.

Event callback signature:

~~~cpp
void VISE_CALL on_config_event(
    void* user,
    vise_str_view_t name,
    vise_str_view_t payload_json);
~~~

Подписка на config:

~~~cpp
vise_status_t subscribe_config(
    const vise_host_api_v1* host,
    void* plugin_state,
    vise_handle_t* out_handle)
{
    if (!host || !plugin_state || !out_handle) {
        return VISE_ERR_INVALID_ARG;
    }

    constexpr std::size_t required_size =
        offsetof(vise_host_api_v1, unsubscribe_event) +
        sizeof(host->unsubscribe_event);

    if (host->abi_major != VISE_ABI_MAJOR ||
        host->abi_minor < 3 ||
        host->size < required_size ||
        !host->subscribe_event ||
        !host->unsubscribe_event) {
        return VISE_ERR_NOT_SUPPORTED;
    }

    return host->subscribe_event(
        host->ctx,
        view_of("steamcontroller:config"),
        &on_config_event,
        plugin_state,
        out_handle);
}
~~~

Пример assumes PluginState type is available in this translation unit. The callback must:
- verify state pointer;
- verify event name and payload lengths;
- copy borrowed JSON payload;
- parse within a bounded size/depth;
- validate schema and all numeric values;
- publish immutable config;
- catch all exceptions before returning through C ABI.

Event emission:

~~~cpp
vise_status_t emit_json_event(
    const vise_host_api_v1* host,
    const char* event_name,
    const std::string& json_payload)
{
    if (!host || !event_name) {
        return VISE_ERR_INVALID_ARG;
    }

    constexpr std::size_t required_size =
        offsetof(vise_host_api_v1, emit_event) +
        sizeof(host->emit_event);

    if (host->abi_major != VISE_ABI_MAJOR ||
        host->abi_minor < 3 ||
        host->size < required_size ||
        !host->emit_event) {
        return VISE_ERR_NOT_SUPPORTED;
    }

    const std::size_t event_name_len = std::strlen(event_name);
    if (event_name_len == 0 ||
        event_name_len > VISE_EVENT_MAX_NAME_BYTES ||
        json_payload.size() > VISE_EVENT_MAX_PAYLOAD_BYTES) {
        return VISE_ERR_INVALID_ARG;
    }

    return host->emit_event(
        host->ctx,
        {event_name, event_name_len},
        {json_payload.data(), json_payload.size()},
        VISE_EVENT_EMIT_NONE);
}
~~~

If called from a non-script thread, VISE queues event delivery to the script tick thread. Do not emit a high-frequency telemetry event every poll. Emit on state transition or at a low diagnostic rate.

Constants from VISE header:
- VISE_EVENT_MAX_NAME_BYTES = 128;
- VISE_EVENT_MAX_PAYLOAD_BYTES = 32768;
- VISE_EVENT_EMIT_DEFERRED = 1u << 0;
- VISE_EVENT_EMIT_EXCLUDE_SELF = 1u << 1.

## 8. Config publication

Recommended pattern:
- Event callback creates a complete validated ControllerConfig.
- Store it as immutable snapshot.
- Worker loads snapshot at start of processing cycle.
- Worker uses one consistent config for the entire frame.
- Profile switch resets transient Mapper state after publishing.
- Invalid config never partially mutates active config.

Example:

~~~cpp
void publish_config(
    PluginState& state,
    ControllerConfig next)
{
    auto snapshot =
        std::make_shared<const ControllerConfig>(std::move(next));

    state.config.store(
        std::move(snapshot),
        std::memory_order_release);
}
~~~

This can allocate memory in the event callback, which runs on script tick. Do not call it from camera detour.

For lock-free polling on high-frequency worker, test whether the chosen atomic snapshot is lock-free on target build. Correctness is more important than assuming a lock-free implementation. Never add a blocking lock to detour.

## 9. Worker startup and shutdown

Worker requirements:
- owns backend open/close;
- owns its SDL_Gamepad handle;
- calls SDL_UpdateGamepads() before reading state;
- uses bounded polling interval;
- publishes state with sequence number;
- releases logical actions on stop;
- does not call game natives;
- does not use SDL_PollEvent or SDL_PumpEvents on worker;
- closes the gamepad before SDL subsystem shutdown.

Suggested pseudocode:

~~~cpp
void controller_worker(PluginState& state)
{
    Sdl3Backend backend;

    if (!backend.initialize()) {
        // Publish backend error to the script side.
        return;
    }

    while (!state.stopping.load(std::memory_order_acquire)) {
        const auto config =
            state.config.load(std::memory_order_acquire);

        NormalizedInputState input{};
        if (backend.update(input)) {
            // Mapper uses config snapshot and current runtime context.
            // Publish output to sinks outside the hook.
        }

        // Wait until next deadline; do not busy-spin.
    }

    // Release every held logical action before closing the device.
    backend.shutdown();
}
~~~

The worker must be joined outside the detour. A thread should not join itself.

Shutdown order:
1. Set stopping=true.
2. Wake worker wait.
3. Worker releases logical actions and exits.
4. Join worker.
5. Clear camera delta mailbox.
6. Remove event subscriptions.
7. Unregister tick callback.
8. Remove hook if possible.
9. Keep detour-accessed data alive until no call can still use it.

If hook removal returns VISE_ERR_UNAVAILABLE, keep hook state valid and do not destroy memory used by it. VISE documents that a module which registered a hook remains loaded until process exit.

## 10. CMake dependency integration

Current repository build requires the VISE SDK include path and the pinned nlohmann/json 3.12.0 package. SDL is not yet linked.

After adding SDL dependency, native target can use:

~~~cmake
find_package(SDL3 3.4.10 CONFIG REQUIRED)

target_link_libraries(SteamControllerVI PRIVATE SDL3::SDL3)
target_compile_definitions(SteamControllerVI PRIVATE SCVI_HAS_SDL3=1)
~~~

This accepts SDL 3.4.10 or later; it does not pin 3.4.22 by itself. Release build must pin the selected SDL source/package version in its dependency manifest or build environment and verify runtime version.

If SDL shared library is used:
- ensure the correct SDL3 DLL is deployed next to the plugin or in a trusted search path;
- record runtime SDL version;
- fail backend initialization with an explicit error if the wrong DLL is loaded;
- avoid accidentally binding to another plugin's incompatible SDL3.dll.

The VISE SDK include path remains:

~~~powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR="C:/path/to/VISE-SDK/include"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
~~~

## 11. JSON parser

The repository already uses nlohmann/json 3.12.0. The root CMake configuration requires the exact version and verifies the downloaded release archive with SHA-256. The dependency is linked to the native plugin and config tests. Its MIT license is recorded in THIRD_PARTY_NOTICES.md.

The native parser in controller_config.cpp already implements bounded input size, schema v1/v2 dispatch, typed field checks, validation, serialization and exception handling. Keep these guarantees when the Event Bus bridge is added. Add an explicit nesting-depth limit if the chosen parser/API path does not already enforce one.

Parser requirements:
- UTF-8 input;
- bounded maximum payload;
- bounded nesting depth;
- explicit object/array/string/number/bool/null types;
- reject NaN/Inf if parser accepts extensions;
- no unchecked integer-to-float overflow;
- distinguish missing field from default value;
- report field path;
- catch exceptions;
- no memory pointer escapes parser lifetime.

Do not add a second JSON library without a measured requirement. Keep the pinned dependency, its hash, license notice and tests synchronized.

## 12. C ABI callback safety

Every callback visible to VISE must:
- match exact calling convention;
- not throw across ABI;
- respect user pointer lifetime;
- validate all pointers and lengths;
- avoid accessing unavailable host fields;
- avoid long blocking tasks;
- avoid game native calls from non-script threads;
- make borrowed view lifetimes explicit.

VISE callback thread contexts are not interchangeable:
- tick and Event Bus callbacks run on script tick thread;
- hook detour runs on game thread;
- UI draw callbacks run on overlay render thread;
- key callbacks may run on game window thread.

Keep this distinction in function comments and tests.

## 13. Implementation milestones by file

| File / module | First implementation | Test |
|---|---|---|
| controller_config.hpp | Complete enums and profile fields | Compile-time / unit |
| controller_config.cpp | Defaults, validation helpers | Invalid and valid config tests |
| controller_state.hpp | Normalized state contract | Normalization tests |
| sdl3_backend.cpp | Init, discovery, open, polling, close | SDL hardware matrix |
| mapper.cpp | Touch, gyro, paddles, output frame | Pure unit tests |
| config_validation.cpp | JSON to typed config | Schema tests |
| vise_bridge.cpp | Event subscribe/emit and status | VISE runtime integration |
| camera_hook.cpp | Target validation and detour registration | Camera hook tests |
| game_control_sink.cpp | Verified output path only | End-to-end game test |
| main.luau | UI Kit page and storage | UI persistence test |

## 14. Definition of done for native core

- [ ] Plugin lifecycle still works without controller connected.
- [ ] SDL3 dependency and runtime version are validated.
- [ ] Device discovery and close are stable.
- [ ] Worker owns all SDL_Gamepad handles.
- [ ] Normalized state has documented units and ranges.
- [ ] Mapper has no VISE or SDL dependencies.
- [ ] Config is validated twice: Luau UX layer and native authority layer.
- [ ] Event Bus uses bounded payloads and copied borrowed views.
- [ ] Detour has exact verified signature.
- [ ] Detour uses only process-lifetime state and bounded atomics.
- [ ] GameControlSink is an actual tested output path, not a placeholder.
- [ ] All held controls are released on error, disconnect and shutdown.
- [ ] No thread joins or object destruction occur inside detour.

## 15. References

- [VISE C ABI specification](https://github.com/letilav0/VISE/blob/main/docs/abi.md)
- [VISE public C header](https://github.com/letilav0/VISE/blob/main/sdk/include/vise.h)
- [VISE function hooks](https://github.com/letilav0/VISE/blob/main/docs/hooks.md)
- [VISE modding guide](https://github.com/letilav0/VISE/blob/main/docs/modding-guide.md)
- [SDL3 Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SteamControllerVI implementation guide](IMPLEMENTATION_GUIDE.md)
- [SteamControllerVI mapper algorithms](MAPPER_AND_ALGORITHMS.md)


## 14. Game context provider and diagnostics

The repository now contains a portable `IGameContextProvider` contract and a VISE adapter.

The adapter runs from the VISE script tick. It checks the `natives` capability before calling NativeInvoker. It currently reads only the local ped handle, on-foot state and current vehicle handle. These calls are selected from the pinned SDK's binary-verified Native list. The VISE `is_menu_open` API reports VISE menu/UI state; it must not be described as the GTA VI pause-menu state.

Missing capability or missing native results produce `Unknown` rather than a guessed mode. Aiming, swimming, aircraft and weapon-wheel states remain reserved until their native signatures are verified.

The plugin logs provider status changes and normalized context transitions. It does not log every tick. Each context log contains mode, source availability, player validity, VISE menu state, on-foot state and vehicle state. Log entries are sent through `host->log()`; the plugin does not create a private log file, and VISE controls the output destination. See [Game context provider](GAME_CONTEXT.md).

A manual GTA VI smoke test on 2026-12-28 observed `source=available`, `player=valid`, `OnFoot` and `InVehicle`. The sample also contained intermediate `Unknown` states. Their cause and duration are not established. The observed script-tick rate was approximately 24.5–27.7 Hz in that session; this is an observation, not a timing guarantee.

Basic runtime reading is now observed, but do not connect profile switching yet. Repeat the test with the game build fingerprint and VISE runtime/ABI recorded, check open/close VISE menu transitions, and investigate the intermediate `Unknown` states. Unit tests still cover only the pure classifier and transition tracker.

# Backend устройства: Steam Controller (2026) и SDL3

Дата проверки: 2026-12-30.

## 1. Назначение

Backend читает физический контроллер и выдаёт SDL-независимые samples. Он не знает правил управления GTA VI и не вызывает VISE natives, не внедряет игровые команды и не изменяет игровую память.

**Статус реализации:** `Sdl3Backend`, модель device/capability/sample, input probe и тесты преобразования добавлены в `feature/sdl3-input-backend`. Сборка и аппаратная работа должны быть подтверждены CI и ручной проверкой. Полную матрицу USB/Puck/Bluetooth ещё нельзя считать пройденной. См. [SDL3 Input POC](SDL3_INPUT_POC.md).

Рекомендуемая стратегия:
1. SDL3 — основной backend для стандартных кнопок, осей, touchpads, gyro, accelerometer и базового rumble.
2. Дополнительный HID backend — только для функций, которые SDL 3.4.x не экспонирует, и только после подтверждения протокола.
3. Mapper получает единый формат данных. Он не зависит от того, прочитаны данные из SDL или HID.

Не запускать два backend одновременно для одного устройства без явной схемы ownership. Не подавать один и тот же input в игру дважды.

## 2. Аппаратные возможности

По спецификации Valve Steam Controller (2026) имеет:

| Часть | Аппаратная функция | Проектное требование |
|---|---|---|
| A/B/X/Y, D-pad, bumpers, triggers, View/Menu | Стандартные игровые элементы | Читать через SDL Gamepad API |
| Thumbsticks | Два TMR stick с capacitive touch | Читать оси через SDL; touch проверить отдельно |
| Trackpads | Два квадратных trackpad 34.5 mm, haptic feedback, pressure-sensitive click | Проверить количество, finger count, координаты и pressure |
| Rear grip buttons | Четыре assignable grip buttons | Проверить четыре SDL paddle buttons независимо |
| Gyro | 6-axis IMU | Проверить gyro sensor и оси |
| Grip Sense | Две capacitive зоны на задних рукоятях | Для Steam Triton читать цифровые состояния из SDL MISC5/MISC6; raw capacitance не доступна |
| Haptics | Четыре мотора: два LRA в trackpads и два LRA в grips | Разделить generic rumble и per-motor HD haptics |
| Wireless | 2.4 GHz Steam Controller Puck | Тестировать отдельно |
| Wired | USB-C | Тестировать отдельно |
| Bluetooth | Bluetooth connection | Тестировать отдельно |

Valve указывает для Puck wireless режимов приблизительно 8 ms full end-to-end и 4 ms polling interval при измерении на расстоянии 5 m. Не переносить эти цифры на Bluetooth или USB без собственных измерений.

## 3. Версия SDL

Рекомендуемая версия для разработки и release: **SDL 3.4.22**.

- SDL 3.4.10 — минимальная версия, в release notes которой указана поддержка нового Steam Controller и исправление rumble для него.
- SDL 3.4.22 — выбранная и закреплённая в CMake стабильная версия baseline на 2026-12-30.
- CMake закрепляет исходный архив SDL 3.4.22 по SHA-256 и собирает static target. Не обновлять SDL без отдельного аппаратного regression test.

SDL 3.4.x не содержит публичный typed CapSense API; SDL помечает CapSense типы и функции как доступные начиная с SDL 3.6.0. При этом драйвер Steam Triton в SDL 3.4.22 публикует цифровые состояния касания стиков и Grip Sense как mapped Gamepad buttons MISC3–MISC6. Feature branch декодирует эти состояния в отдельные типизированные поля только для распознанного Steam Triton. Значения capacitance/pressure через эти поля не доступны.

Ссылки:
- [SDL releases](https://github.com/libsdl-org/SDL/releases)
- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL Steam Controller (2026) tracking issue](https://github.com/libsdl-org/SDL/issues/15471)
- [SDL gamepad header](https://github.com/libsdl-org/SDL/blob/main/include/SDL3/SDL_gamepad.h)

## 4. Поддержка по категориям

| Функция | SDL 3.4.22 | Комментарий |
|---|---|---|
| Buttons / sticks / triggers | Да | Проверить gamepad mapping |
| Four paddles | Да, стандартные enum позиции | Проверить физический порядок |
| Two touchpads | Да, Gamepad touchpad API | Использовать runtime count |
| Touch state | Да | bool down |
| Touch X/Y | Да | Нормализованные координаты 0..1, origin сверху слева |
| Touch pressure | API выдаёт значение | Фактический диапазон проверить на устройстве |
| Gyroscope | Да, если backend экспонирует sensor | Backend запрашивает включение и проверяет результат |
| Accelerometer | Да, если backend экспонирует sensor | Backend запрашивает включение; единицы m/s², включая gravity |
| Standard rumble | Да, если устройство поддерживает | Low/high frequency rumble; не HD haptics |
| Per-trackpad HD haptics | Нет общей гарантии | Нужен отдельный проверенный transport |
| Grip / stick touch | Цифровые mapped states для Steam Triton | MISC3/4 = касание стиков; MISC5/6 = Grip Sense. Generic CapSense API отсутствует до SDL 3.6.0 |
| Отдельный цифровой pressure-click bit | Не гарантирован общим layout | Не выводить из аналогового trigger без проверенного порога |

Наличие API в заголовке не гарантирует, что драйвер Windows или режим соединения предоставляет это поле. Capability определяется во время работы.

## 5. SDL initialization и жизненный цикл

Использовать SDL Gamepad subsystem.

~~~cpp
#include <SDL3/SDL.h>

bool init_sdl_gamepad()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        return false;
    }
    return true;
}
~~~

Реализованное правило lifecycle: `Sdl3Backend` вызывает `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` один раз на экземпляр и балансирует вызов через `SDL_QuitSubSystem(SDL_INIT_GAMEPAD)`.

Общие правила:
- вызывать SDL_InitSubSystem один раз в lifecycle backend;
- балансировать его своим SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
- не вызывать SDL_Quit(), если plugin не владеет всеми SDL subsystems процесса;
- не смешивать SDL headers одной версии и DLL другой версии;
- не использовать SDL_Gamepad* после SDL_CloseGamepad();
- при disconnect сбрасывать digital states, gyro transient state и camera delta.

Проверить deployment DLL отдельно. Если CMake выбирает shared SDL target, положить нужную SDL3 DLL в контролируемый каталог, из которого VISE может её загрузить. Не полагаться на случайную SDL3.dll из PATH или от другого мода.

## 6. Обнаружение и открытие устройства

Использовать Gamepad API, а не случайные raw joystick button indices.

~~~cpp
#include <SDL3/SDL.h>

struct OpenedController {
    SDL_Gamepad* pad = nullptr;
    SDL_JoystickID instance_id = 0;
};

bool open_gamepad(SDL_JoystickID id, OpenedController& out)
{
    if (!SDL_IsGamepad(id)) {
        return false;
    }

    SDL_Gamepad* pad = SDL_OpenGamepad(id);
    if (!pad) {
        return false;
    }

    out.pad = pad;
    out.instance_id = id;
    return true;
}

void close_gamepad(OpenedController& opened)
{
    if (opened.pad) {
        SDL_CloseGamepad(opened.pad);
        opened.pad = nullptr;
    }
    opened.instance_id = 0;
}
~~~

Discovery flow:
1. Инициализировать SDL Gamepad subsystem.
2. Получить список candidate gamepads.
3. Для каждого candidate проверить SDL_IsGamepad().
4. Получить имя, GUID/VID/PID, instance ID и sensor/touchpad counts.
5. Если найдено несколько устройств, сравнить identity с сохранённой записью.
6. Открыть выбранное устройство.
7. Выполнить capability probe.
8. Сформировать BackendCapabilities.
9. При закрытии устройства сбросить всё состояние, связанное с ним.

Рекомендации:
- записывать SDL_GetGamepadName(), GUID, optional serial, path, VID/PID, product/firmware version и instance ID;
- не выбирать устройство только по строке имени;
- VID/PID использовать как дополнительный фильтр, а не единственный критерий;
- при нескольких контроллерах сначала использовать сохранённую identity, затем явный выбор пользователя;
- если identity нестабильна, предложить нажать кнопку на нужном устройстве и определить его через state transition;
- не открывать все найденные gamepads без причины.

## 7. Четыре задние кнопки

SDL_GamepadButton содержит четыре paddle enum:

~~~cpp
const bool left_upper =
    SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_PADDLE1);

const bool left_lower =
    SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2);

const bool right_upper =
    SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1);

const bool right_lower =
    SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2);
~~~

Названия SDL указывают верхнюю/основную и нижнюю/вторичную paddle под соответствующей рукой. Реальный порядок на Steam Controller нужно проверить физически. Нажать каждую кнопку отдельно и подтвердить, что состояния не перепутаны.

Не объединять две кнопки одной стороны. Конфигурация должна иметь четыре независимых binding:
- left_upper;
- left_lower;
- right_upper;
- right_lower.

Для Steam Triton feature branch использует проверенную таблицу SDL 3.4.22 mapping: MISC1 = QAM, TOUCHPAD = левый клик тачпада, MISC2 = правый клик тачпада, MISC3/MISC4 = касания левого/правого стика, MISC5/MISC6 = Grip Sense левой/правой рукоятки. Эти семь сигналов публикуются в typed SteamControllerSample и не дублируются в generic button array. Для других устройств Misc остаются обычными mapped buttons.

Семейство распознаётся по VID 0x28DE и product IDs 0x1302, 0x1303, 0x1304, 0x1305, соответствующим Steam Triton wired/BLE и receiver interfaces в SDL 3.4.22. Проверка имени устройства не используется.

## 8. Touchpad API

SDL3 предоставляет:
- SDL_GetNumGamepadTouchpads();
- SDL_GetNumGamepadTouchpadFingers();
- SDL_GetGamepadTouchpadFinger().

Пример чтения одного пальца:

~~~cpp
struct TouchSample {
    bool down = false;
    float x = 0.0F;
    float y = 0.0F;
    float pressure = 0.0F;
    bool valid = false;
};

TouchSample read_touch(SDL_Gamepad* pad, int touchpad, int finger)
{
    TouchSample sample{};

    sample.valid = SDL_GetGamepadTouchpadFinger(
        pad,
        touchpad,
        finger,
        &sample.down,
        &sample.x,
        &sample.y,
        &sample.pressure);

    return sample;
}
~~~

Перед чтением:
- получить touchpad count через SDL_GetNumGamepadTouchpads();
- получить finger count через SDL_GetNumGamepadTouchpadFingers(pad, touchpad);
- проверить, что index находится в пределах доступного количества;
- не считать, что finger 0 — единственный возможный контакт;
- в первой версии разрешить один палец на каждом pad, но корректно игнорировать лишние fingers и показать это в diagnostics.

Семантика:
- x/y — нормализованные координаты 0..1, начало в верхнем левом углу;
- down — состояние контакта;
- pressure — значение от backend. Измерить диапазон при лёгком касании, сильном касании и нажатии.

Не использовать pressure как analog click, пока не проверено:
- что значение стабильно;
- что диапазон не меняется между firmware/connection modes;
- что есть надёжный release threshold;
- что удержание не вызывает дрожание значения.

### Relative delta правого тачпада

1. При touch down сохранить стартовые координаты.
2. На последующих sample вычислять delta от предыдущих координат.
3. На первом sample после touch down не генерировать camera delta.
4. На touch release сбросить previous coordinate.
5. При disconnect, focus loss и camera lock сбросить накопленные delta.
6. Применить sensitivity, deadzone, axis inversion и max step.
7. Передать dx/dy в CameraDeltaSink, не в системный курсор.

~~~cpp
float dx = current_x - previous_x;
float dy = current_y - previous_y;

dx *= sensitivity_x;
dy *= sensitivity_y;

if (invert_x) dx = -dx;
if (invert_y) dy = -dy;

dx = std::clamp(dx, -max_step, max_step);
dy = std::clamp(dy, -max_step, max_step);
~~~

Коэффициент перевода нормализованного delta в игровой look unit не является аппаратной константой. Настроить его экспериментально на целевом GTA VI build. Сохранять дробную часть между sample, чтобы маленькие движения не терялись.

## 9. Gyroscope и accelerometer

SDL sensor API:
- SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO);
- SDL_GamepadHasSensor(pad, SDL_SENSOR_ACCEL);
- SDL_SetGamepadSensorEnabled(pad, type, true);
- SDL_GamepadSensorEnabled(pad, type);
- SDL_GetGamepadSensorDataRate(pad, type);
- SDL_GetGamepadSensorData(pad, type, values, count).

Sensors disabled by default. Сначала вызвать SDL_GamepadHasSensor(), затем включить сенсор.

~~~cpp
bool enable_gyro(SDL_Gamepad* pad)
{
    if (!SDL_GamepadHasSensor(pad, SDL_SENSOR_GYRO)) {
        return false;
    }

    return SDL_SetGamepadSensorEnabled(pad, SDL_SENSOR_GYRO, true);
}

bool read_gyro(SDL_Gamepad* pad, float out[3])
{
    return SDL_GetGamepadSensorData(
        pad, SDL_SENSOR_GYRO, out, 3);
}
~~~

Gyroscope values:
- values[0] — rotation rate around X / pitch;
- values[1] — rotation rate around Y / yaw;
- values[2] — rotation rate around Z / roll;
- unit — radians per second.

Accelerometer:
- values[0] — X;
- values[1] — Y;
- values[2] — Z;
- unit — m/s²;
- measurement includes gravity.

SDL orientation convention for a controller held in front:
- -X to +X: left to right;
- -Y to +Y: bottom to top;
- -Z to +Z: farther to closer.

The orientation axes do not change automatically when a controller is rotated. Plugin needs an explicit axis mapping for the expected player grip.

### Gyro pipeline

1. Read sample and timestamp.
2. Check validity and age.
3. Subtract calibrated bias from each axis.
4. Apply configurable deadzone.
5. Apply low-pass filter.
6. Apply activation gate.
7. Convert angular rate to relative camera delta using elapsed sample time.
8. Apply sensitivity and inversion.
9. Clamp maximum output.
10. Submit to the same camera output path as right touchpad.

Do not integrate gyro indefinitely into absolute orientation unless a validated sensor fusion algorithm is added. For mouse-like gyro aim, integrate angular rate for elapsed sample time and send relative delta.

### Calibration

- Попросить пользователя удерживать контроллер неподвижно.
- Собирать gyro samples в течение заданного окна.
- Вычислять среднее смещение для X/Y/Z.
- Отклонять calibration, если samples слишком мало, variance слишком высокая или sensor отсутствует.
- Сохранять bias на device identity только если identity стабильна.
- Повторить calibration после reconnect, если проверка показала, что bias изменился.

Окно 1.0 s — стартовая настройка, а не требование аппаратуры.

### Activation modes

Предлагаемые значения:
- off;
- always;
- while_touching_right_pad;
- while_aiming;
- while_holding_modifier.

while_aiming требует проверенного GTA VI aim-state source для целевого build. Не придумывать native hash или не выводить aiming из случайной анимации. Пока источник не подтверждён, использовать пользовательский modifier или касание правого тачпада.

## 10. Standard rumble и HD haptics

SDL_RumbleGamepad() принимает:
- low_frequency_rumble: Uint16 0..65535;
- high_frequency_rumble: Uint16 0..65535;
- duration_ms: Uint32.

~~~cpp
bool play_basic_rumble(
    SDL_Gamepad* pad,
    float low,
    float high,
    Uint32 duration_ms)
{
    const auto to_u16 = [](float value) -> Uint16 {
        value = std::clamp(value, 0.0F, 1.0F);
        return static_cast<Uint16>(value * 65535.0F);
    };

    return SDL_RumbleGamepad(
        pad,
        to_u16(low),
        to_u16(high),
        duration_ms);
}
~~~

Это generic low/high rumble. Он не доказывает, что plugin может независимо управлять:
- left trackpad LRA;
- right trackpad LRA;
- left grip motor;
- right grip motor.

Не называть generic rumble функцией HD haptics.

SDL_RumbleGamepadTriggers() описан как trigger rumble, currently supported only on Xbox One devices. Не использовать его как Steam Controller trackpad feedback.

SDL_SendGamepadEffect() может отправлять controller-specific effect bytes, но нужен проверенный payload устройства. Не отправлять guessed payload и не переносить неизвестные HID bytes в production. Создать отдельный HapticsBackend, проверять device/firmware, ограничивать частоту и отключать backend после ошибки output.

## 11. CapSense и цифровые touch states

SDL документирует SDL_GamepadCapSenseType, SDL_GamepadHasCapSense() и SDL_GetGamepadCapSense() как API, доступные начиная с SDL 3.6.0. В SDL 3.4.22 этих публичных функций нет.

Но отсутствие typed CapSense API не означает отсутствие всех соответствующих сигналов. SDL 3.4.22 HIDAPI driver для Steam Triton преобразует четыре capacitive state bits в mapped Gamepad buttons:
- MISC3 — левый thumbstick touch;
- MISC4 — правый thumbstick touch;
- MISC5 — левый Grip Sense;
- MISC6 — правый Grip Sense.

Feature branch распознаёт Steam Triton по VID/PID, переносит эти значения в отдельные поля ControllerSample::steam_controller и убирает исходные Misc aliases из generic button array. Для остальных устройств такая перекодировка не выполняется.

Ограничения:
- поля являются цифровыми состояниями touch, а не analog capacitance readings;
- не включать SDL_GAMEPAD_CAPSENSE_* в сборку на SDL 3.4.22;
- runtime capability каждого сигнала проверять через mapped button support;
- не считать Grip Sense rear paddle: rear paddles остаются четырьмя независимыми кнопками;
- переход на SDL 3.6.0 потребует отдельного comparison и hardware regression tests.

Ссылки на реализацию: [SDL 3.4.22 Steam Triton driver](https://github.com/libsdl-org/SDL/blob/release-3.4.22/src/joystick/hidapi/SDL_hidapi_steam_triton.c) и [SDL 3.4.22 gamepad mapping](https://github.com/libsdl-org/SDL/blob/release-3.4.22/src/joystick/SDL_gamepad.c).

## 12. Steam Client и режим подключения

SDL issue #15471 отслеживает поддержку Steam Controller (2026) и сообщения о разнице firmware / BLE reports. Не предполагать единую схему доступа для всех сценариев.

Проверить отдельно:
- USB, Steam client закрыт;
- USB, Steam client запущен;
- 2.4 GHz Puck, Steam client закрыт;
- 2.4 GHz Puck, Steam client запущен;
- Bluetooth, Steam client закрыт;
- Bluetooth, Steam client запущен;
- GTA VI запущена через обычный workflow VODKA Launcher.

Для каждого теста записывать capabilities, GUID/serial/path и состояние устройства. GUID не гарантирует различение двух одинаковых контроллеров; serial/path следует проверять отдельно. Если Steam Input или другой процесс меняет input path, обнаружить потерю advanced capabilities и вывести статус. Не открывать второй raw path, пока не изучено ownership устройства.

## 13. Worker loop и thread safety

SDL документация устанавливает:
- SDL_PollEvent() может вызвать SDL_PumpEvents() и должен вызываться только на main thread;
- SDL_PumpEvents() должен вызываться только на main thread;
- SDL_UpdateGamepads() безопасен для вызова с любого потока;
- если SDL gamepad events отключены, приложение должно самостоятельно вызывать SDL_UpdateGamepads();
- getter functions, используемые здесь, имеют свои thread-safety contracts — соблюдать их отдельно.

Текущий `Sdl3Backend` сохраняет состояние gamepad-event processing и по умолчанию отключает gamepad events. В этом режиме backend вызывает `SDL_UpdateGamepads()` перед enumeration/polling. При shutdown он восстанавливает предыдущее состояние events. Это режим для worker-контекста, который не владеет SDL event loop.

Standalone `scvi_input_probe --event-log` временно включает gamepad events. Пробник вызывает `SDL_PollEvent()` на главном потоке и записывает каждый `SDL_EVENT_GAMEPAD_BUTTON_DOWN` и `SDL_EVENT_GAMEPAD_BUTTON_UP` с временной меткой. В event mode backend не вызывает дополнительный `SDL_UpdateGamepads()`: обновление и создание событий выполняет SDL event loop. Команда `--self-test-events` проверяет очередь и декодирование событий без физического контроллера.

Предпочтительная схема для VISE plugin, который не управляет SDL main loop игры:
- вызывать SDL_UpdateGamepads() в controller worker;
- читать thread-safe gamepad state getters;
- не вызывать SDL_PollEvent или SDL_PumpEvents в worker;
- обновлять device list только через APIs с подтверждённым thread contract;
- иметь одного owner для open/close;
- не закрывать SDL_Gamepad, пока другой поток читает его.

Если нужны add/remove events, организовать event dispatcher на корректном thread context после проверки конкретного SDL API contract.

Worker cycle:
1. Проверить stop flag.
2. Вызвать SDL_UpdateGamepads().
3. Прочитать все необходимые controls и sensors.
4. Нормализовать и timestamp samples.
5. Запустить Mapper.
6. Опубликовать latest state и edge events.
7. Дождаться следующего poll deadline.
8. При stop закрыть device и завершиться.

Не использовать busy loop. Применять interruptible wait вне hook.

## 14. Runtime capability model

~~~cpp
struct SteamControllerCapabilities {
    bool recognized = false;
    bool qam = false;
    bool left_touchpad_click = false;
    bool right_touchpad_click = false;
    bool left_stick_touch = false;
    bool right_stick_touch = false;
    bool left_grip_touch = false;
    bool right_grip_touch = false;
};

struct BackendCapabilities {
    bool gamepad = false;
    bool left_touchpad = false;
    bool right_touchpad = false;
    bool touch_pressure = false;
    bool gyro = false;
    bool accelerometer = false;
    bool left_upper_paddle = false;
    bool left_lower_paddle = false;
    bool right_upper_paddle = false;
    bool right_lower_paddle = false;
    bool generic_rumble = false;
    bool trackpad_hd_haptics = false;
    bool grip_hd_haptics = false;
    SteamControllerCapabilities steam_controller{};
};
~~~

true означает, что функция реально доступна у открытого устройства и прошла runtime probe. false означает недоступность или отсутствие проверки. Не выводить capabilities только из device name.

## 15. Backend acceptance checklist

Реализация кода не означает прохождение аппаратного acceptance. Отдельная инструкция находится в [SDL3_INPUT_POC.md](SDL3_INPUT_POC.md).

- [x] SDL 3.4.22 закреплена в CMake по версии и SHA-256.
- [x] SDL Gamepad subsystem lifecycle реализован.
- [x] Enumeration, open/close и runtime capability probe реализованы.
- [x] Buttons, sticks, triggers, touchpads, pressure and available sensors are sampled.
- [x] Disconnect clears the sample and closes the opened handle.
- [x] Probe prints compile-time and linked SDL versions.
- [ ] Runtime status is published through the VISE bridge.
- [ ] Устройство найдено по USB.
- [ ] Устройство найдено через Puck.
- [ ] Устройство найдено по Bluetooth.
- [ ] Device identity стабильна после reconnect.
- [ ] Каждая стандартная кнопка проверена независимо.
- [ ] Все четыре paddles проверены независимо.
- [ ] Два touchpad найдены без предположений о порядке индексов.
- [ ] Touch down/up работает.
- [ ] Координаты имеют ожидаемое направление.
- [ ] Pressure range записан и проверен.
- [ ] Gyro доступен и включается.
- [ ] Gyro units и axes проверены.
- [ ] Accelerometer units и axes проверены.
- [ ] Generic rumble проверен.
- [ ] HD haptics не выводится из generic rumble.
- [x] Steam Triton mapped stick-touch and Grip Sense digital states are decoded into typed fields.
- [ ] Analog CapSense values are not exposed by the SDL 3.4.22 baseline.
- [ ] Disconnect освобождает все логические кнопки.
- [ ] Поведение Steam Client open/closed записано.
- [ ] Нет race при close/reopen устройства.

## 16. Ссылки на API

- [SDL Gamepad API](https://wiki.libsdl.org/SDL3/CategoryGamepad)
- [SDL_GetGamepadTouchpadFinger](https://wiki.libsdl.org/SDL3/SDL_GetGamepadTouchpadFinger)
- [SDL_GetNumGamepadTouchpads](https://wiki.libsdl.org/SDL3/SDL_GetNumGamepadTouchpads)
- [SDL_GamepadHasSensor](https://wiki.libsdl.org/SDL3/SDL_GamepadHasSensor)
- [SDL_SetGamepadSensorEnabled](https://wiki.libsdl.org/SDL3/SDL_SetGamepadSensorEnabled)
- [SDL_GetGamepadSensorData](https://wiki.libsdl.org/SDL3/SDL_GetGamepadSensorData)
- [SDL_SensorType](https://wiki.libsdl.org/SDL3/SDL_SensorType)
- [SDL_GamepadButton](https://wiki.libsdl.org/SDL3/SDL_GamepadButton)
- [SDL_RumbleGamepad](https://wiki.libsdl.org/SDL3/SDL_RumbleGamepad)
- [SDL_GamepadCapSenseType](https://wiki.libsdl.org/SDL3/SDL_GamepadCapSenseType)
- [SDL_UpdateGamepads](https://wiki.libsdl.org/SDL3/SDL_UpdateGamepads)
- [SDL_GamepadEventsEnabled](https://wiki.libsdl.org/SDL3/SDL_GamepadEventsEnabled)
- [SDL_SetGamepadEventsEnabled](https://wiki.libsdl.org/SDL3/SDL_SetGamepadEventsEnabled)
- [SDL_PollEvent](https://wiki.libsdl.org/SDL3/SDL_PollEvent)
- [SDL_GamepadButtonEvent](https://wiki.libsdl.org/SDL3/SDL_GamepadButtonEvent)
- [SDL_SetGamepadEventsEnabled](https://wiki.libsdl.org/SDL3/SDL_SetGamepadEventsEnabled)
- [Steam Controller specifications](https://store.steampowered.com/hardware/steamcontroller)
- [Steam Controller (2026) SDL support issue](https://github.com/libsdl-org/SDL/issues/15471)
- [Linux HID Steam driver](https://github.com/torvalds/linux/blob/master/drivers/hid/hid-steam.c)

Linux HID driver — reference for protocol study only. It is not a ready-made Windows backend.

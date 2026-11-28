# Статус разработки и окружение

Обновлено: 2026-11-26.

## Где мы
- ТЗ: блоки 0 (управление), 3 (Performance FX) согласованы; 4 (UI) — черновик; блок 2 (движки) — MEMBRANE согласован, остальные движки черновик. Блок 1 (паттерны и секвенция) — ещё не разобран отдельно, основные решения в блоке 0.
- Окружение готово: сборка прошивки + эмулятор работают в облачной песочнице Claude (проверено на Felucca).
- Код хранится в этом репозитории (github.com/tutelws/fm1-op-69).
- **Первая полная версия** (2026-11-26): всё из блоков 0, 2, 3, 4 — 11 инструментов, секвенсор, UNDO, Performance FX, GLO, LFO, хранение, темы HOME. Нагрузка в эмуляторе ~31 % CPU на полном бите. Тесты: `./build.sh --host` (app/tests/*.txt).
- Решено без пользователя (поправить при желании): тема UMAMI — абстрактные лампы, «уютно-странно»; проекты без имён (PROJECT n), 16 китов.

## База — решено
- fm1-base (github.com/charlesvestal/fm1-base, MPL-2.0, подмодуль `base/`) поверх felucca-bsp: платформа сообщества (экран, шрифты, клавиши, LED с 3 уровнями, звук, MIDI, хранение), симулятор на компьютере, сборка. На нём X0X, FoMni, CTL-1 и др.
- Наш код — `app/` (GPL-3.0-only). Сборка: `./build.sh` (прошивка), `./build.sh --host` (симулятор + тесты из `app/tests/`).
- FM1 Open — только справочно (распиновка, API).

## Сборка (проверено)
- Тулчейн: `~/.jieli/toolchain` (jieli-linux-toolchains-20260730.1; `curl -fL https://pkgman.jieliapp.com/s/linux-toolchain | tar -xJ`).
- AC79 SDK: `git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK`.
- Felucca собирается за ~14 с: `AC79_SDK=~/fw-AC79_AIoT_SDK JIELI_TOOLCHAIN=~/.jieli/toolchain ./build.sh` → build/felucca.fwsc. Нужны Python Pillow + fontTools.

## Цикл разработки и тестов
- Основной цикл — в облачной песочнице: сборка .fwsc → headless-прогон в fm1-live (JIT) → снимок всей панели (экран + доли свечения LED) + звук.
- fm1-live собран из исходников (github.com/joakimeriksson/fm1-emu) с заглушкой ALSA: `PKG_CONFIG_PATH=<dir с alsa.pc> cargo build --release -p fm1-live` (alsa.pc → системная libasound.so.2).
- Прогон: `FM1_BENCH_KEYS='2500:C4,...' fm1-live --fwsc X.fwsc --shot 4000 --midi none` → work/panel.ppm (1280×820), доли свечения LED, пик звука. `--record DIR` — кадры каждые 16 мс + аудио; `--lcd-only`. 4 с эмуляции за ~2 с.
- Ввод: `T:PLAY`, `T:PLAY^` (отпустить), `T:C4@100` (нота, velocity), `T:e0:+3` (энкодер), `T:pot:512` (MASTER), `T:mHEX` (MIDI); `@FILE` — скрипт из файла.
- fm1-emu (CLI, интерпретатор, ~85× медленнее) — только для отладки.
- Пользователь играет и слушает в fm1-live у себя (Windows).

## Окружение Claude (облачная песочница)
- Settings → Capabilities → Allowed websites: `pkgman.jieliapp.com`, `jl-update.oss-cn-shenzhen.aliyuncs.com`, `gitee.com`, `*.gitee.com` + стандартные сайты (crates.io, github.com).
- Запуск готовых скачанных бинарников заблокирован — всё собираем из исходников.

## Справочно (из FM1 Open)
- LED — аппаратно только вкл/выкл (яркость — ШИМ в прерывании сканирования); кнопки: OCT_DOWN, OCT_UP, FX, SCL(=SEL), ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC; энкодеры: 0 SELECT, 1 ALGORITHM, 2–5 KNOB1–4, 6 PRESETS; MASTER — АЦП; клавиши 0..26 = F3..G5 (чёрные: 1,3,5,8,10,13,15,17,20,22,25); аудио 44,1 кГц, блок 128 кадров.
- Снапшоты убраны (по решению пользователя): 13 слотов проектов по 16 КБ. Mute: SEQ + чёрная — инструмент; в режиме SEQ тап по шагу — mute, удержание — правка; SEQ + белые — всегда порядок паттернов; SEQ + SELECT — паттерн для правки.
- Решено без пользователя: тап по пустому шагу в режиме SEQ ставит инструмент; тап — короче 400 мс без ручек; новый порядок паттернов сбрасывает выбор «EDIT n».
- VELOCITY решено без пользователя: вход SEQ + EDIT; 13 форм; уровни по умолчанию 127/85/45; OCT± применяет/отменяет и возвращает на прошлый экран; белые клавиши на этом экране не трогают шаги; в STEP EDIT микросдвиг теперь и на SELECT.

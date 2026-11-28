# FM1 OP-69

Кастомная прошивка драм-машины для M-VAVE FM-1: 11 синтезированных инструментов, 16-шаговый секвенсор с цепочками паттернов и Performance Mode, где сыгранные эффекты записываются на шаги (по мотивам PO-12, роллы — по мотивам CyDrums Dash, звук — ориентир Erica Synths Pērkons HD-01 и Syntakt).

Лицензия: GPL-3.0-only. Построено на [fm1-base](https://github.com/charlesvestal/fm1-base) и [felucca-bsp](https://github.com/hugelton/felucca-bsp) (MPL-2.0).

## Статус: всё из ТЗ реализовано (первая версия), проверено в симуляторе и эмуляторе

- **11 инструментов** на чёрных клавишах, 7 движков: MEMBRANE (KICK / 808 / TOM), CLAP, SNARE, METAL (C.HAT / O.HAT / CYMBAL, закрытый глушит открытый), TRASH (LO-FI), RISER, BASS. Страницы **SEL / ENV / FX** на KNOB1–4, у каждого движка свои параметры и график удара.
- **Секвенсор**: 16 паттернов × 16 шагов, цепочки (SEQ + белые), BPM (SELECT), свинг (ALGORITHM). **REC**: белые — пошаговая запись, чёрные — живая с квантайзом. Микросдвиг, роллы, pitch, velocity на шаге (STEP EDIT), p-lock'и, мультивыбор с пропорциональными ручками.
- **UNDO/REDO** на октавах (тейк = круг паттерна), удаление аккордами с OCT−, копия паттерна SEQ + OCT+, mute инструмента SEQ + чёрная, mute шага тапом в режиме SEQ (зажать шаг — правка), SEQ + SELECT — паттерн для правки, SEQ + EDIT — экран VELOCITY (формы акцентов, 3 уровня, RUSHING OR DRAGGING?!).
- **Performance FX**: EDIT + белые, 16 эффектов в 4 рядах, ручки во время удержания, запись на шаги с REC, экран PERF FX SEQ с mute. Роллы в стиле Dash (рампы velocity и питча, ускорение).
- **GLO**: DELAY, REVERB, LO-FI на посылах (чёрные + SELECT), COMP / DRIVE и SIDECHAIN от бочки на мастере.
- **LFO**: зажать LFO + крутить параметр; на инструмент или на шаг; страница LFO (SELECT выбор, OCT− удалить).
- **Хранение**: работа сохраняется сама, SAVE — проект в свой слот (13 слотов), SAVE долго — кит в библиотеку, PRESET — киты, GLO долго — проекты. Диалоги на октавах.
- **HOME**: темы «Созвездие» и «UMAMI» (HOME + SELECT), реагируют на удары и Performance FX.
- Нагрузка в эмуляторе: ~31 % CPU на полном бите с ревером и дилеем.

![HOME](docs/img/home_hit.png) ![ENGINE](docs/img/engine_kick.png) ![ENV](docs/img/env_tom.png)

## Сборка

```
git clone --recursive https://github.com/tutelws/fm1-op-69
./build.sh            # прошивка: app/build/op69.fwsc
./build.sh --host     # симулятор на компьютере + тесты (app/tests/*.txt)
```

Нужны Linux-тулчейн JieLi и три файла JieLi AC79 SDK — см. [base/README.md](base/README.md) и [статус окружения](docs/design/status-dev-setup.md). Проверка на «железе» — в эмуляторе [fm1-live](https://github.com/joakimeriksson/fm1-emu): `fm1-live --fwsc app/build/op69.fwsc`.

## Структура

| Путь | Что |
|---|---|
| `app/ui.c`, `app/ui_draw.c` | интерфейс: клавиши, кнопки, ручки, подсветка; экраны |
| `app/store.c` | флеш: работа, киты, проекты |
| `app/dsp/drum.c` | звук: 7 движков, фильтр и драйв на инструменте, микс |
| `app/dsp/seq.c`, `fx.c`, `lfo.c` | секвенсор, эффекты (GLO и Performance FX), LFO |
| `app/tests/` | сценарии для симулятора (нажатия, снимки экрана, звук) |
| `base/` | fm1-base (подмодуль) |
| `docs/design/` | ТЗ |

## Документация

- [Блок 0 — база, железо, управление](docs/design/block-0-controls.md)
- [Блок 2 — движки и эффекты](docs/design/block-2-engines.md)
- [Блок 3 — Performance FX](docs/design/block-3-performance-fx.md)
- [Блок 4 — UI и экраны](docs/design/block-4-ui-screens.md)
- [Статус разработки и окружение](docs/design/status-dev-setup.md)

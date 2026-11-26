# FM1 OP-69

Кастомная прошивка драм-машины для M-VAVE FM-1: 11 синтезированных инструментов, 16-шаговый секвенсор с цепочками паттернов и Performance Mode, где сыгранные эффекты записываются на шаги (по мотивам PO-12, роллы — по мотивам CyDrums Dash, звук — ориентир Erica Synths Pērkons HD-01 и Syntakt).

Лицензия: GPL-3.0-only. Построено на [fm1-base](https://github.com/charlesvestal/fm1-base) и [felucca-bsp](https://github.com/hugelton/felucca-bsp) (MPL-2.0).

## Статус: этап M0

- Три инструмента MEMBRANE играют: 1 KICK, 2 808, 3 TOM (чёрные клавиши 1–3). Остальные 8 выбираются, но пока молчат.
- Страницы звука на KNOB1–4: **SEL** — ENGINE, **ENV** — огибающие, **FX** — фильтр, драйв, velocity.
- **ARP** — выбранный инструмент на всех клавишах, октавы на OCT−/OCT+.
- **HOME** — инструменты огоньками, реагируют на удары.
- Подсветка: выбранный инструмент ярко, играющие тускло, кнопка текущей страницы.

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
| `app/app.c` | интерфейс: клавиши, кнопки, ручки, экран, подсветка |
| `app/dsp/drum.c` | звук: движок MEMBRANE, фильтр, драйв, микс |
| `app/tests/` | сценарии для симулятора (нажатия, снимки экрана, звук) |
| `base/` | fm1-base (подмодуль) |
| `docs/design/` | ТЗ |

## Документация

- [Блок 0 — база, железо, управление](docs/design/block-0-controls.md)
- [Блок 2 — движки и эффекты](docs/design/block-2-engines.md)
- [Блок 3 — Performance FX](docs/design/block-3-performance-fx.md)
- [Блок 4 — UI и экраны](docs/design/block-4-ui-screens.md)
- [Статус разработки и окружение](docs/design/status-dev-setup.md)

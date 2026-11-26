# FM1 OP-69

Кастомная прошивка драм-машины для M-VAVE FM-1: 11 синтезированных инструментов, 16-шаговый секвенсор с цепочками паттернов и Performance Mode, где сыгранные эффекты записываются на шаги (по мотивам PO-12, роллы — по мотивам CyDrums Dash, звук — ориентир Erica Synths Pērkons HD-01 и Syntakt).

Статус: проектирование, код прошивки ещё не начат.

## Документация

ТЗ — в [`docs/design`](docs/design):

- [Блок 0 — база, железо, управление](docs/design/block-0-controls.md)
- [Блок 2 — движки и эффекты](docs/design/block-2-engines.md)
- [Блок 3 — Performance FX](docs/design/block-3-performance-fx.md)
- [Блок 4 — UI и экраны](docs/design/block-4-ui-screens.md)
- [Статус разработки и окружение](docs/design/status-dev-setup.md)

## База

Аппаратный слой — [felucca-bsp](https://github.com/hugelton/felucca-bsp) (MPL-2.0). Тестирование — в эмуляторе [fm1-emu](https://github.com/joakimeriksson/fm1-emu).

# ТЗ FM-1 Drum Firmware — Блок 2: движки и эффекты

Статус: черновик 2026-11-26 (ред. 3). MEMBRANE согласован.

## 2.0 Общий принцип
У каждого инструмента три страницы по 4 ручки: ENGINE (кнопка SEL), ENV, FX + LFO. Страницы могут отличаться по движкам и перестраиваться под модель (подпись ручки меняется вместе с моделью).
Базовый FX-шаблон: Filter (влево LP / вправо HP / центр выкл) · Reso · Drive (сатурация после фильтра, аналоговый «жир», dry/wet как Perkons) · Velocity (громкость удара по умолчанию; velocity на шаге из STEP EDIT её переопределяет).
Длинные звуки продолжают звучать после своего шага. Наложения нет: повторный удар того же инструмента гасит прошлый за 5–10 мс.
Velocity «как у живого барабана»: влияет на громкость и яркость (клик, глубина питча, шум/яркость атаки). Обязательно для MEMBRANE, SNARE, хэтов; по возможности — для всех.
Pitch: ручка Tune задаёт базу, ARP и pitch на шаге транспонируют от неё.

## 2.1 MEMBRANE — 1 Kick, 2 808, 3 Tom (согласовано)
- ENGINE: Tune · Click · Body · Model (KICK / TOM / 808)
  - Click — морф типов атаки по ходу ручки: импульс-щелчок → шумовой «тук» → FM-«пинг»; уровень растёт вместе с ходом. При TOM подпись «Stick».
  - Body — wavefold: синус обрастает обертонами и «рычит» (характер Perkons).
- ENV: Decay · Pitch Amt · Pitch Time · Curve. При Model = 808 ручка Curve становится Glide (обязательно).
- FX: шаблон (Drive — аналоговая сатурация, ориентир — Perkons).
- Диапазоны: KICK Tune 30–120 Гц, Decay до ~1,5 с; 808 по нотам C0–C2, Decay до ~4 с; TOM 60–400 Гц, Decay до ~2 с.
- По умолчанию 1 = KICK, 2 = 808, 3 = TOM.

## 2.2 CLAP — 4
- ENGINE: Tone · Hands (1–6) · Spread · Room
- ENV: Decay · Snap · Humanize · Attack
- FX: шаблон

## 2.3 SNARE — 5
- ENGINE: Tune · Body · Noise · Snappy
- ENV: Body Decay · Noise Decay · Pitch Amt · Pitch Time
- FX: шаблон

## 2.4 METAL — 6 CH, 7 OH, 8 Cymbal
- ENGINE: Tune · Metal · Color · Noise
- ENV: Decay · Attack · Hold · Choke (6/7)
- FX: шаблон
- CH и OH не связаны по тембру; OH глушится CH.

## 2.5 TRASH — 9
- ENGINE: Tune · Bits · Rate · Chaos
- ENV: Decay · Pitch Drop · Stutter · Gate
- FX: Filter · Reso · Ring · Velocity

## 2.6 RISER — 10
- ENGINE: Source (шум ↔ тон) · Start Pitch · End Pitch · Sweep
- ENV: Length (1–16 шагов, синхр.) · Curve · Tail · Attack
- FX: шаблон
- Может звучать дольше шага; повторный удар перезапускает его.

## 2.7 BASS — 11
- Морфящий: Wave — крайнее левое SUB, середина пила/квадрат, крайнее правое NOISE (идея из OP-1 Field).
- ENGINE: Wave · Cutoff · Reso · Env Mod
- ENV: Decay · Accent · Slide · Attack
- FX: Drive · Crush · Sub · Velocity

## 2.8 GLO
Страницы по кругу нажатием GLO:
1. DELAY (BBD-стиль): Time · Feedback · Tone · Wow — посыл
2. REVERB: Size · Decay · Damp · Pre-delay — посыл
3. LO-FI (TE-стиль): Bits · Rate · Wow/Flutter · Hiss — посыл
4. COMP / DRIVE (мастер): Amount · Release · Drive · Output
5. SIDECHAIN: Amount · Release · Shape; источник всегда Kick (1); зажать чёрную + SELECT — насколько этот инструмент «качается».
Посыл: на странице эффекта зажать чёрную(ые) + SELECT.

## Нагрузка на CPU (следить)
Ревер, METAL×3 + TRASH, роллы до 16.

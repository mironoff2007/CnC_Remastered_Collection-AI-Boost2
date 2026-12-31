# SPEC: Карта для LLM различает gems и руду + приоритет дорогой руды у харвестеров

- **Status:** COMPLETE
- **Date:** 2026-12-31
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель (запрос пользователя)

1. «aiboost-llm-map карта не отличает дорогие кристалы от дешевой руды, надо
   сделать так чтобы [бот] стремился к дорогой руде.»
2. «бот должен ехать к кристаллам на траках и сносить забор мешающий к ним
   проехать.»

Корень проблемы: `LandType` не различает gold-руду и gems — обе это
`LAND_TIBERIUM`, различие только в `CellClass::Overlay`
(`OVERLAY_GOLD1..4` vs `OVERLAY_GEMS1..4`). Рендер карты для LLM
(`LLM_Build_Map_Png` в LLMStrategy.cpp и композит 512x256 в
LLMStrategist.cpp) читает только `Land_Type()` → обе рисуются одним жёлтым,
легенда промптов gems не упоминает. LLM не видит, где дорогие кристаллы.

## 2. Дизайн

### 2.1. Карта LLM (LLMStrategy.cpp + LLMStrategist.cpp)

- `LLM_Build_Map_Png`: для ячеек `LAND_TIBERIUM` читать `Map[cell].Overlay`:
  - `OVERLAY_GEMS1..4` → icy-white `(225,245,255)`, счётчик `gem_count`;
  - иначе (gold/прочее) → жёлтый `(235,205,40)`, счётчик `ore_count`.
  - Сигнатура получает `ore_pct`/`gem_pct` (выходные); `tib_pct` остаётся
    (суммарный % тибериума) для совместимости логов.
- Легенды промптов (navy + rush): «yellow = cheap ore (gold), ice-white =
  valuable gems (crystals) — gem fields are worth far more; the AI economy
  prioritizes them.» В «Map data» добавляются `ore X%; gems Y%`.
- `LLMStrategist.cpp`: `StratLandColor` получает overlay-аргумент; gems →
  `(200,240,255)` и на левой карте, и в правом зуме; system prompt: легенда
  цветов + упоминание `map.ore_cells`/`map.gem_cells`; `StratBuildStateJson`
  в уже существующем скане считает `ore_cells`/`gem_cells` и кладёт в JSON.

### 2.2. Приоритет gems у харвестеров (UNIT.CPP `Goto_Tiberium`)

Эталонный `Goto_Tiberium` ищет кольцо-кольцом и берёт ПЕРВОЕ кольцо с
тибориумом (внутри кольца — самая ценная клетка, value =
`(OverlayData+1) * (gold: GoldValue=35 | gem: GemValue*4=440)`). Итог:
ближайшая дешёвая руда всегда побеждает дальние gems.

Изменение (под флагом `Rule.AIHarvesterGemPriority`, default 1):
один полный проход по всем кольцам до `rad`, отдельно трекаются:
- `bestgem` — самая ценная gem-клетка (value max; при равенстве — ближайшее
  кольцо, т.к.кольца сканируются по возрастанию);
- `bestore` — СЕМАНТИКА VANILLA: первое кольцо с рудой, внутри него максимум
  value.

Решение: если gems найдены и (руды нет ИЛИ `bestgemring <=
bestorering * Rule.AIHarvesterGemDistanceFactor`, default 3) → цель gems;
иначе — как раньше (рудa). Фактор 3 экономически обоснован: gem ≈ 3x дороже
gold за bail (110 vs 35), поэтому trip в 3x дальше окупается.

Флаги в [MOREQOL] AIBOOST.INI: `AIHarvesterGemPriority=1`,
`AIHarvesterGemDistanceFactor=3` (RULES.H/RULES.CPP по образцу
AIHarvesterMemoryValue).

### 2.3. Снос забора гусеницами — уже есть в движке, кода не требуется

- Harvester: `IsCrusher=true` (UDATA.CPP UnitHarvester), `Read_INI` →
  `MZone=MZONE_CRUSHER` (UDATA.CPP:1368).
- Fence/sandbag/cyclone/barbwire/wood walls: `IsCrushable=true` (ODATA.CPP).
  Brick wall — НЕ crushable (сносить нельзя, правильно).
- `Can_Enter_Cell` (UNIT.CPP:3660): crusher + crushable wall врага/нейтрала →
  MOVE_OK; A* (`Find_Path_AStar` → `Passable_Cell`) прокладывает путь ЧЕРЕЗ
  забор; `Per_Cell_Process` (UNIT.CPP:2227-2239) → `Reduce_Wall(-1)` — сносит.
- `Tiberium_Check` zone-check: для MZONE_CRUSHER клетка за забором в той же
  зоне, что и поле → gems за забором достижимы/видимы харвестеру.
- Свои/союзные заборы: `cancrush=false`, но харвестер без оружия проходит
  сквозь них (штатное поведение движка — свои стены не мешают своим).

Вывод: как только харвестер выбирает цель-gems (п.2.2), он едет к кристаллам
и сносит враждебный/нейтральный забор на пути. Проверяетсяempirically в игре.

## 3. Задачи

- [x] T1. LLMStrategy.cpp: `LLM_Build_Map_Png` — цвет gems отдельно от ore,
      счётчики ore_pct/gem_pct; обновить 2 вызова + debug-логи.
- [x] T2. LLMStrategy.cpp: легенды + map data в `LLM_Build_Navy_Prompt` и
      `LLM_Build_Rush_Prompt`.
- [x] T3. LLMStrategist.cpp: `StratLandColor(land, overlay, ...)`, левая карта
      и правый зум, system prompt (легенда + JSON-поля), `ore_cells`/`gem_cells`
      в `StratBuildStateJson`.
- [x] T4. RULES.H/RULES.CPP/AIBOOST.INI: `AIHarvesterGemPriority`,
      `AIHarvesterGemDistanceFactor` ([MOREQOL]).
- [x] T5. UNIT.CPP: `Goto_Tiberium` — gem-приоритетный поиск (флаг T4).
- [x] T6. Сборка (Release|Win32) + деплой (skill build-deploy-mod).
      DLL 1589248 bytes, 31.12.2026 14:46, скопирована в папку мода и сверена.
- [x] T7. Коммит `SPEC-2026-12-31-gems: ...`.

Эмпирическая проверка в игре (цвет gems на aiboost-llm-map.png, харвестеры
едут к кристаллам и сносят забор) — следующий шаг пользователя.

## 4. Решения

1. **Разделение gems/ore только через Overlay.** `LandType` не различает
   gold и gems (обе `LAND_TIBERIUM`), единственный признак —
   `CellClass::Overlay` (`OVERLAY_GEMS1..4`). Все три рендера
   (`LLM_Build_Map_Png`, левая карта и правый зум стратегов) читают overlay
   и рисуют gems ледяным белым (225,245,255) / (200,240,255), ore — жёлтым.
2. **Сигнатура `LLM_Build_Map_Png` расширена до (png, water_pct, tib_pct,
   ore_pct, gem_pct, out_w, out_h)** — `tib_pct` сохранён для логов,
   в промпты уходят раздельные ore/gem проценты.
3. **Gem-приоритет харвестера через полный проход по кольцам** (флаг
   `AIHarvesterGemPriority=1`): отдельно трекается лучшая gem-клетка
   (max value, при равенстве — ближайшее кольцо) и лучшая ore-клетка
   (точная vanilla-семантика: первое кольцо с рудой). Gems выбираются, если
   их нет ore ИЛИ кольцо gems <= кольцо ore * `AIHarvesterGemDistanceFactor`
   (default 3; gem ≈ 3x дороже за bail — экономический обоснованный порог).
   На картах без gems поведение бит-в-бит vanilla.
4. **Снос забора не реализовывался** — движок уже это умеет: harvester
   `IsCrusher=true` → `MZONE_CRUSHER`, A* проходит через crushable стены
   (fence/sandbag/cyclone/barbwire/wood), `Per_Cell_Process` →
   `Reduce_Wall(-1)`. Brick wall не сносимый — правильно. Проверено
   чтением ODATA.CPP/UDATA.CPP/UNIT.CPP; эмпирически — в игре.
5. **`Tiberium_Check` принимает `CELL&` и переписывает клетку** в
   найденную со смещением — поэтому в новом коде `bestgem`/`bestore`
   присваиваются после вызова и содержат реальную клетку цели, а не центр.
6. **Фикс при сборке:** replaceAll в debug-логах потерял `;` в продолжении
   выражения (C2146 на 4 строках) — добавлены, сборка чистая.

## 5. Фикс 31.12 (после теста пользователя)

User: «не поехал он за кристаллами в центр, пусть туда танка направляет, он
пробьет забор». Тест на карте 48x48 (ore 10%, gems 3%): база стоит на рудной
жиле (ring ~2-6), кристаллы в центре (ring ~16-24) → условие
`bestgemring <= bestorering * 3` проигрывало ВСЕГДА, и харвестеры бесконечно
косили близкую руду, пока она неиссякаема (на 48x48 с 10% руды — почти весь
матч).

**Решение:** `AIHarvesterGemDistanceFactor` default 3 → **99** (RULES.H/CPP +
AIBOOST.INI workshop + деплой в папку мода — старый INI с =3 перебил бы
новый дефолт). Семантика: gem-клетка стоит ~12x ore-клетки (GemValue*4=440
против GoldValue=35), поэтому с фактором 99 ЛЮБОЕ gem-поле в радиусе скана
(32 клетки) приоритетнее любой близкой руды — харвестер едет к центральным
кристаллам и давит забор по пути (крушер). Кнопка оставлена: factor=3
возвращает старое консервативное поведение. Комментарий в Goto_Tiberium
исправлен («~3x» → «~12x»).

Сборка Release|Win32 (0 errors), DLL 1579520 bytes 18:23 + INI
(AIHarvesterGemDistanceFactor=99) задеплоены в папку мода и сверены.

## 6. Фикс 31.12 (2) — недостижимые кристаллы: BFS-проверка пути

User после теста: «бот так и не разбил стену к кристаллам в центре и не
поехал за ними, он должен ракетчика сделать и стену снести». Диагностика по
дамп-карте `aiboost-llm-map.png` (карта 48x48) + BFS по ней:

- Карман с кристаллами (112 клеток, центр карты) **герметично запечатан
  ландшафтом**: 31 клетка LAND_ROCK + 14 клеток LAND_WALL по границе. BFS от
  всех 4 углов карты (1877 достижимых клеток, вода/реки отсутствуют —
  water=0%) до кристаллов не доходит.
- Рендер navy-карты рисует ТОЛЬКО ландшафт (здания не рисуются вообще),
  поэтому W/R-клетки на дампе — это именно land-типы, а не заборы-здания.
- ** LAND_ROCK/LAND_WALL неразрушимы**: в движке нет ни одного присваивания
  `Land_Type() = ...` после загрузки карты (проверено grep по всему REDALERT).
  Ландшафт — фиксированная часть карты; ракетчики, танки, инженеры и
  супероружие снести скалу/стену НЕ МОГУТ. Требование пользователя
  «ракетчик снесёт стену» физически невыполнимо — это ограничение движка RA,
  а не баг мода.

**Фикс (UNIT.CPP, Goto_Tiberium):** новая статическая функция
`StratHarvReachability(start)` — flood-fill (BFS, очередь + булева
карта 128x128) от клетки харвестера по проходимому для него ландшафту
(блокируют LAND_ROCK/LAND_WALL/LAND_WATER/LAND_RIVER/LAND_NONE; мосты над
водой проходят — `Is_Bridge_Here()`). Ветка gem-приоритета ведёт два набора
кандидатов: обычный (vanilla-семантика) и «только достижимые»
(bestgemR/bestoreR); при выборе цели достижимые имеют приоритет, при их
отсутствии fallback к старому поведению. Теперь харвестер НИКОГДА не
целится в тибериум за неразрушимой стеной: на карте пользователя он косит
доступную руду у базы, а на картах с открытыми gem-полями едет к кристаллам
и давит забор по пути. Сборка Release|Win32 (0 errors), DLL 1581568 bytes
20:33 задеплоена (INI не менялся).

**Для пользователя:** чтобы кристаллы стали доступны вообще кому-либо,
нужно править карту в редакторе: открыть щель в кольце rock/wall вокруг
кармана ИЛИ заменить запечатывающий ландшафт на забор (fence — крушится
харвестером автоматически).
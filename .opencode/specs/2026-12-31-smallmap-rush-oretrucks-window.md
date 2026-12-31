# SPEC: Малая карта — танковый раш охотится на ore trucks, защищает свои и ломает базу через «окно»

- **Status:** COMPLETE
- **Date:** 2026-12-31
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель (запрос пользователя)

«на такой мелкой карте при танковом раше бот должен атаковать ore track и
защищать свои и искать окно для атаки на базу»

Три поведения на маленьких картах при TANK_RUSH / TANYA_GROUND:
1. **Атаковать ore trucks** — волна охотится на харвестеры врага, пока они
   живы (голод экономики).
2. **Защищать свои** — наши харвестеры под охраной (уже есть: HarvGuards,
   до 3 танков, работают под ЛЮБОЙ директивой независимо от LLM —
   `StratUpdateHarvesterGuards`, LLMStrategist.cpp:8330).
3. **Искать окно для атаки на базу** — когда вражеских trucks не осталось,
   база штурмуется через «окно»: проходимую наземную клетку вдали от вражеских
   орудий, а не слепой flank waypoint (фиксированное смещение 12 клеток,
   которое может упасть за стену / в линию турелей).

## 2. Дизайн

### 2.1. Определение «малой карты» — `StratIsSmallMap()`

Кэш на матч (как `StratTanyaDropJustified`): stride-2 скан всей карты,
площадь играбельных клеток (LAND_NONE — вне карты). Малая карта ⟺
`area <= Rule.AISmallMapMaxCells` (новый флаг [MOREQOL], default 9216 =
96x96 — та же граница, что `bigMap` в Chinook-гейте). 64x64 и 96x96 карты =
малые; 128x128 (максимум движка, MAP_CELL_W/H=128) = не малая.
Если карта ещё не загружена (inMap==0) — НЕ кэшировать, повторить в тик.

### 2.2. «Окно» — `StratFindWeakWindow(enemy, baseX, baseY, preferSide, ...)`

Кольцевой скан (Чебышёв 4..16 клеток вокруг базы врага, только периметр
кольца ≈ 1056 клеток):
- клетка должна быть наземно-проходима (та же формула, что water-separation
  BFS: water/river/rock/wall/none блокируют; мосты проходят);
- клетка не покрыта зданием (обход цепочки `Cell_Occupier()` →
  `What_Am_I() == RTTI_BUILDING`) — там волна не может стоять;
- дистанция до КАЖДОГО вражеского оборонительного здания (Tesla/Turret/
  Pillbox/CamoPillbox/FlameTurret) >= 4 клетки — «слабое» окно;
- score = 3*d(предпочитаемая сторона) + 2*max(0, r-8) - min(d_орудия, 12);
  минимальный score → окно. Бонус стороны атаки директивы (тот же offset
  стол, что у flank waypoint).
Стоимость: ~6.5k итераций, ~100k int-операций worst case — пренебрежимо на
тире директивы (90 кадров). Возврат false → остаётся слепой flank waypoint.

### 2.3. `StratOrderTankRush` — малая-карта доктрина

- `smallMap = StratIsSmallMap()`.
- Если малая карта: `truckTgt = StratFindHarvesterFarthestFromTurrets(enemy)`
  (любой truck врага, подальше от его орудий — безопасная цель).
  - truckTgt найден → `rushTgt = truckTgt` (перекрывает ground_target LLM —
    на малых картах охота на trucks приоритетна по просьбе пользователя);
    waypoint остаётся flank (волна догоняет truck где угодно).
  - truckTgt нет и есть building target → waypoint заменяется на окно
    (`StratFindWeakWindow`), rushTgt = здание (или UNITS-цель как раньше).
- большие карты: поведение бит-в-бит прежнее (ground_target LLM + flank).
- Hold-ветка (волна не собрана) и bridgehead-push не меняются.
- Лог: раз в 30 с «TankRush: house=%d small-map base attack - window at
  (x,y)»; в «wave away» лог добавляется small-map/truck-статус.

### 2.4. Защита своих — без кода

HarvGuards уже работают: до 3 танков-охранников на наши харвестеры, стреляют
в любую вражескую боевую машину в 15 клетках, исключены из волны, освобождаются
когда все харвестеры мертвы. Под TANK_RUSH уже активны (вызов до switch
директив, LLMStrategist.cpp:8330).

### 2.5. Промпт стратегов

В описание ground_target добавлено предложение: на малых картах тактический
слой сам охотится на ore trucks во время ground rush независимо от выбора
LLM (прозрачность доктрины).

## 3. Задачи

- [x] T1. RULES.H/RULES.CPP/AIBOOST.INI: `AISmallMapMaxCells` (default 9216).
- [x] T2. LLMStrategist.cpp: `StratIsSmallMap()` + `StratFindWeakWindow()`.
- [x] T3. LLMStrategist.cpp: `StratOrderTankRush` — малая-карта доктрина
      (truck hunt приоритетен, окно для штурма базы) + логи.
- [x] T4. LLMStrategist.cpp: system prompt — пометка о авто-охоте на малых картах.
- [x] T5. Сборка (Release|Win32) + деплой (skill build-deploy-mod).
      DLL 1579008 bytes, 31.12.2026 15:41, скопирована в папку мода и сверена.
- [x] T6. Коммит.

Эмпирическая проверка в игре (на 64x64/96x96 карте: волна косит ore trucks,
свои под охраной, штурм базы через брешь) — следующий шаг пользователя.

## 4. Решения

1. **Малая карта = площадь играбельных клеток <= `AISmallMapMaxCells`
   (default 9216 = 96x96).** Та же граница, что `bigMap` в Chinook-гейте
   (`StratTanyaDropJustified`) — консистентно с существующей классификацией.
   Стрид-2 скан, кэш на матч; если карта ещё не загружена (inMap==0) — не
   кэшируем (в отличие от TanyaDrop-гейта), повторяем скан в следующем тике.
2. **Охота на ore trucks перекрывает ground_target LLM на малых картах** —
   явная просьба пользователя («при танковом раше бот должен атаковать ore
   track»). Цель — харвестер врага, ДАЛЬШЕ всех от его оборонительных
   зданий (`StratFindHarvesterFarthestFromTurrets`) — минимальный риск
   затаскивать волну под турели. На больших картах поведение прежнее.
3. **Окно = кольцевой скан (Чебышёв 4..16) вокруг базы врага**: наземно
   проходимо (та же bridge-aware формула, что water-separation BFS), не
   покрыто зданием (обход цепочки `Cell_Occupier()`), >= 4 клеток от каждого
   вражеского орудия (Tesla/Turret/Pillbox/CamoPillbox/FlameTurret);
   score = 3*d(сторона атаки) + 2*max(0, r-8) - min(d_орудия, 12).
   Окно используется ТОЛЬКО когда truck-цели нет и есть building target
   (штурм базы); при охоте на trucks waypoint остаётся flank.
4. **Защита своих — без нового кода**: HarvGuards (до 3 танков на наши
   харвестеры) уже работают под ЛЮБОЙ директивой (вызов до switch,
   LLMStrategist.cpp:8330), исключены из волны, стреляют в угрозу в 15
   клетках, освобождаются при гибели всех харвестеров.
5. **`Cell_Techno()` не подходит для проверки «клетка покрыта зданием»** —
   возвращает только БЛИЖАЙШИЙ объект к центру клетки; обход цепочки
   `Cell_Occupier()` → `What_Am_I() == RTTI_BUILDING`.
6. **Фикс при сборке:** идентификатор `small` конфликтует с макросом из
   внешнего заголовка (C2632 «bool followed by char») — переименован в
   `isSmall`.

## 5. Фикс 31.12 (после теста пользователя)

Лог матча 18:05 (карта 48x48, total_cells=2304): `SmallMap gate:
playable_cells=4096 small=no (max=9216)` — 48x48 = 2304 <= 9216 должен быть
`small=yes`. Баг: `StratIsSmallMap` сканировал всю сетку движка 128x128
(MAP_CELL_W/H), а padding-клетки вокруг карты 48x48 НЕ LAND_NONE → 4096
образцов stride-2 = «площадь» 16384 → не малая. Фикс: скан ограничен
прямоугольником карты (Map.MapCellX/Y/Width/Height), при
Width/Height<=0 — false без кэша. Теперь 48x48/64x64/96x96 → small=yes и
доктрина (охота на ore trucks + окно) включается. Сборка чистая, DLL 1579520
bytes 18:23 задеплоена.

## 6. Фикс 31.12 (вторая итерация): охота только на УГРОЖАЮЩие траки

Запрос пользователя: «атака танками ore траков должна быть если траки
занимают ресурс, добываемый ботом, или близко к его базе, а то в прошлой игре
атаковал ore траки мои, но игнорировал базу, а они были прям рядом с моей
базой».

Лог матча 20:01-20:07 (SCM05EA, карта 48x48, house=13): LLM выбрал
`ground_target=BUILDINGS`, но малая-карта доктрина перекрыла выбор -
`wave away - 4 tanks ready, ground_target=BUILDINGS [small-map: hunting ore
trucks]` - и волна гонялась за траками игрока, которые добывали руду ПРЯМО
РЯДОМ С БАЗОЙ ИГРОКА ( IGNORING the base itself). Старая доктрина охотилась
на ЛЮБОЙ живый truck врага (`StratFindHarvesterFarthestFromTurrets(enemy)`
без фильтра).

### 6.1. Правило угрозы экономике — `StratHarvesterThreatensEconomy(house, harv)`

Наземные силы охотятся на харвестер врага ТОЛЬКО когда truck угрожает нашей
экономике:
- **(a) Занимает ресурс, добываемый ботом**: в пределах
  `Rule.AITruckHuntContestRadius` (default 6 клеток) от ЛЮБОГО живого
  харвестера НАШЕЙ дома - наши харвестеры и есть те, кто добывает «наш»
  ресурс; truck рядом с ними стоит на том же поле. Покрывает и дальние gem-
  поля, куда наши траки доехали (доктрина AIHarvesterGemPriority).
- **(b) Близко к базе бота**: в пределах `Rule.AITruckHuntBaseRadius`
  (default 10 клеток) от ЛЮБОГО живого здания нашего дома.

Truck, который косит руду вдали рядом с базой врага, НЕ атакуется - волна
держит цель LLM (BUILDINGS/UNITS) или ломает базу через «окно» (раздел 2.3).

### 6.2. Точки применения (все три наземных пути охоты)

1. `StratOrderTankRush`, малая-карта ветка: `truckTgt` теперь ищет через
   `StratFindHarvesterFarthestFromTurrets(enemy, house)` - из КВАЛИФИЦИРОВанных
   траков выбирается самый подальше от орудий врага (та же scoring-формула).
   Нет квалифицированных → truckTgt=NONE → штурм базы через окно (как раньше
   когда траков не осталось вовсе).
2. `StratOrderTankRush`, `ground_target == "HARVESTERS"`: вместо фильтра
   «exposed» (>12 клеток от зданий врага) - то же правило угрозы; нет
   квалифицированных → волна держит building target.
3. `StratOrderHuntHarvesters` (стратегия HUNT_HARVESTERS): тот же фильтр; нет
   квалифицированных → наземная сила держится (не тратится на траки у базы
   врага). Воздушные цели HARVESTERS (air_target_type) и ChronoTrap НЕ
   тронуты - пользователь просил про танки.

### 6.3. Диагностика и конфиг

- Лог (раз в 30 с на дом, внутри
  `StratFindHarvesterFarthestFromTurrets`): `TruckHunt: house=%d %d enemy
  truck(s) alive, none threatens our economy (contestR=%d baseR=%d) - wave
  keeps its target` - проверка в aiboost-action.log.
- `SmallMap gate` лог: «rush harasses threatened ore trucks».
- Новые [MOREQOL] кнопки AIBOOST.INI: `AITruckHuntContestRadius=6`,
  `AITruckHuntBaseRadius=10` (0 = built-in default); RULES.H/CPP +
  WorkshopContent INI + INI в папке мода.
- System prompt обновлён: описание HUNT_HARVESTERS и EXCEPTION про малые
  карты теперь объясняют LLM правило угрозы (иначе LLM выбирал бы стратегии,
  которых тактический слой не выполнит).

### 6.4. Задачи

- [x] T7. RULES.H/RULES.CPP/AIBOOST.INI: `AITruckHuntContestRadius` (6),
      `AITruckHuntBaseRadius` (10).
- [x] T8. LLMStrategist.cpp: `StratHarvesterThreatensEconomy` +
      `StratLogTruckHuntSkip` + фильтр в
      `StratFindHarvesterFarthestFromTurrets(owner, threatener)`.
- [x] T9. Три наземных пути охоты (small-map ветка TankRush, HARVESTERS
      ground_target, StratOrderHuntHarvesters) - через фильтр угрозы.
- [x] T10. System prompt + логи.
- [x] T11. Сборка (Release|Win32) + деплой (skill build-deploy-mod).
- [x] T12. Коммит.

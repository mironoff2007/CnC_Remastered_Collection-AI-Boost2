# SPEC: Бот не отзывает переправленные танки — коммит пуша у реки (bridgehead commit)

- **Status:** IMPLEMENTED (30.12.2026) — утверждено пользователем («делай»), код
  написан, DLL собрана и задеплоена; эмпирическая проверка (skirmish river/land/
  island) — следующий шаг
- **Date:** 2026-12-29
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)
- **Связанные спеки:** `2026-12-26-water-transport-landing.md` (amphib op),
  коммиты `b80041a8`, `7304e52b` (LST-десант).

---

## 1. Цель

Пользователь (28.12 игра, river-карта, база бота (30,83) / база врага (26,41),
река поперёк карты): «Бот перебросил танки через реку и боялся пушить всеми и
до конца, отводил обратно, хотя смысла не было. Ему надо было допушить, или
дождаться большего количества и пушить всё равно всеми».

Желаемое поведение:

1. юниты, которые уже переправились за водную преграду (мост или десант),
   **никогда не отзываются домой**;
2. они **допушивают** (получают/удерживают MISSION_ATTACK на цель врага), пока
   дома копится волна;
3. когда волна готова (`AITankWaveMin`) — **пушат все вместе** (существующий
   гейт волны остаётся, но ждёт он дома, а не отзывает передовой отряд);
4. на картах с мостом десантная операция LST не запускается вообще (танки и
   так пройдут по мосту), а на реках без переправы по воде — не тратит ресурсы
   на выгрузку на своём же берегу.

---

## 2. Что уже есть в коде (исследование, 29.12)

Файл `REDALERT\LLMStrategist.cpp`, если не указано иное.

| № | Механика | Где | Проблема |
|---|---|---|---|
| P1 | **Harvester guards** — каждый тик (90 кадров), при ЛЮБОЙ директиве, до 3 свободных не-атакующих боевых машин назначаются «охраной рекордеров» и идут MOVE к рекордерам (дом) | `StratUpdateHarvesterGuards` :3025-3114; пикер :3063-3074 пропускает только `MISSION_ATTACK` (:3071) | Пикер не знает про «коммит»: забирает домой танки, уже маршащие к врагу через реку. При diretive ≠ TANK_RUSH (в логе — почти всё время) `StratOrderTankRush` их не возвращает → танки стоят у дома |
| P2 | **HOLD-ветка TankRush** — при `readyCount < AITankWaveMin` все свободные не-атакующие юниты получают `Assign_Destination(база)` + `MISSION_GUARD_AREA` | `StratOrderTankRush` :3148-3184; пропуски только `MISSION_ATTACK` (:3168) и `MISSION_ENTER` (:3167) | Юниты в `MISSION_MOVE` к вейпоинту (переправа!) отзываются домой — «отводил обратно» |
| P3 | **DEFEND** — все свободные боевые машины → `GUARD_AREA` на базу (кроме атакующих близу базы) | `StratOrderDefend` :6244-6281 (:6276-6279) | При смене директивы на DEFEND весь передовой отряд отзывается через реку |
| P4 | **Диспатч-цикл TankRush** — юнит дальше 10 клеток от вейпоинта получает `MISSION_MOVE` к вейпоинту, **перезаписывая** текущий `MISSION_ATTACK`; вейпоинт = база врага + 12 клеток по `d.attack_side` | :3225-3249 (:3237-3242), `StratComputeFlankWaypoint` :2922-2943 | `attack_side` в логе меняется каждые ~13 с (NORTH→WEST→EAST→WEST…): вейпоинт прыгает, атакующие танки бросают бой и маршируют к новому флангу / назад |
| P5 | **Island gate без учёта мостов** — BFS проходимости сушит `LAND_WATER/LAND_RIVER/LAND_ROCK/LAND_WALL` | `StratLandPathExists` :1123-1170 (:1131-1136), `LLMStrategist_BasesWaterSeparated` :1175-1199; `CellClass::Is_Bridge_Here()` — `CELL.H:227`, `CELL.CPP:3112` | На river-карте с мостом гейт ошибочно = «bases water separated» → запускается бессмысленный LST-десант, а `GroundRushActive` (:2761) гасит ground-доктрину |
| P6 | **Ланд-клетка десанта на своём берегу** — flood-fill воды идёт только по `LAND_WATER` и не пересекает полосу `LAND_RIVER`; в логе 28.12 все landing cells (47,62),(43,63),(50,61)… на ЮГРЕ реки, враг на СЕвере | `StratFindReachableLandingCell` :4148-4220 (:4172, :4211) | «Переправа» выгружает танки на свой берег — смысл отсутствует |

Лог-доказательства (28.12, `aiboost-action.log` / `aiboost-transport.log`):
`Island gate: ... land_path=BLOCKED by water` (22:56:01); `TankRush: wave away
- 4 tanks` (22:57:08); смена side каждые ~13 с (22:57:32+); landing cells на
южном берегу (23:14+).

---

## 3. Требования

### R1 — Side-map: карта «свой/чужой берег» с учётом мостов

**Что:** новый кэшируемый на матч хелпер в `LLMStrategist.cpp`:
`StratBuildSides(HouseClass* house)` — два BFS по клеткам от своей базы (метка
HOME) и от базы врага (метка FAR); непроходимая для суши клетка =
`LAND_WATER/LAND_RIVER/LAND_ROCK/LAND_WALL/LAND_NONE`, **кроме** клеток
`Map[c].Is_Bridge_Here()` (мост проходим для сухопутных). Не посещённые ни от
кого клетки = UNKNOWN. Хелпер `StratUnitSide(house, u)` возвращает метку клетки
юнита (UNKNOWN → считаем «переправившимся», см. R2).
`LLMStrategist_BasesWaterSeparated` переходит на ту же bridge-aware проходуемость.

**AC (R1.1).** River-карта с мостом между базами: в `aiboost-action.log`
`Island gate: ... land_path=exists -> bases_water_separated=0`, AmphibOp не
армится, `LLMStrategist_GroundRushActive` возвращает true (ground-доктрина
включена — танки идут по мосту).
**AC (R1.2).** River-карта без моста / island-карта: `bases_water_separated=1`
(регрессия против текущего поведения десантной спеки).
**AC (R1.3).** BFS выполняется один раз на дом на матч (кэш по match id, образец
`g_SeparatedMatchId` :1172-1173); per-tick стоимости нет.

### R2 — Ноль отзовов переправленных юнитов (ядро)

**Что:** вводится единый предикат «юнит за водной преградой»
(`StratUnitSide(...) == FAR || UNKNOWN`). Он запрещает любой приказ домой
(база/рекордеры/пост охраны) для такого юнита во всех ветках:

1. `StratUpdateHarvesterGuards` (P1): пикер берёт guard'ами только HOME-юнитов;
   FAR-кандидаты пропускаются (throttled-лог при первом пропуске);
2. HOLD-ветка `StratOrderTankRush` (P2): отзываются домой только HOME-юниты;
   FAR-юнит не в `MISSION_ATTACK` получает `MISSION_ATTACK` на цель rush
   («допушить»); FAR в атаке — не трогаем;
3. `StratOrderDefend` (P3): FAR-юниты не получают `GUARD_AREA` на базу —
   оставляем в бою / перецеливаем на ближайшую угрозу или приоритетную цель.

**AC (R2.1).** В игре на river-карте ≥3 танка переправились; при любой
директиве (включая DEFEND и «волна не готова») ни один из них не получает
destination на своей стороне реки; в логе — строки вида
`TankRush: bridgehead commit - N across, pushing` (throttled 30 s).
**AC (R2.2).** Harvester guards при живых рекордерах и трёх переправленных
танках: ни один из трёх не стоит у рекордеров (визуально/лог).
**AC (R2.3).** Land-карта (без воды): поведение байт-в-байт прежнее (гейт
side-map тривиален: все HOME) — нулевая регрессия.

### R3 — Коммит вместо дёрганья (атака не перебивается, сторона липкая)

**Что:**

1. в диспатч-цикле `StratOrderTankRush` юнит с `MISSION_ATTACK` и легальным
   `TarCom` **не** переводится в `MISSION_MOVE` к вейпоинту (P4);
2. сторона атаки липкая на матч: при первом применении rush-директивы дом
   запоминает `d.attack_side` (`g_RushSide[HOUSE_COUNT]`, сброс в
   `LLMStrategist_NewMatch`), далее вейпоинт считается по запомненной стороне,
   пока волна не добита/цель не мертва (лог смены стороны не чаще раза на матч).

**AC (R3.1).** Танк в `MISSION_ATTACK` у базы врага не получает MOVE-приказ от
TankRush (код: единственный путь MOVE к вейпоинту недостижим для атакующего).
**AC (R3.2).** В логе сессии одна и та же side для волны (нет цепочки
NORTH→WEST→EAST…, дёргающей вейпоинты); вейпоинт не прыгает.

### R4 — Amphib op только при реальной переправе

**Что:** `StratOrderAmphibOp`/`StratFindReachableLandingCell` (P6): land-клетка
принимается только если она на FAR-стороне по side-map (R1). Если FAR-клетки
недостижимы (река не пересекается водой) — операция не армится/разармивается с
логом `AmphibOp: no far-shore landing reachable - disarmed`, LST не форсится.
Существующий check `d < homeDist` (:4202) остаётся как дополнительный.

**AC (R4.1).** River-карта без моста: в логе `disarmed`, ни один LST не
строятся форс-постройкой, танки не сажются в LST.
**AC (R4.2).** Island-карта (вода опоясывает обе базы, FAR-клетка достижима):
десант работает как сейчас (регрессия спеки 26.12).

### R5 — Сборка, деплой, проверка

**Что:** по навыку `build-deploy-mod`: MSBuild Release|Win32, деплой
`RedAlert.dll` в `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\`;
skirmish на river-карте (с мостом и без) + регресс на land/island-карте.

**AC (R5.1).** Сборка и деплой успешны (DLL+PDB).
**AC (R5.2).** В skirmish: переправленные танки пушат до конца (или ждут волну
на переднем краю и пушат все вместе); отзовов домой нет.
**AC (R5.3).** Land-карта: поведение прежнее (нулевая регрессия).

---

## 4. Дизайн (фаза-план)

### Фаза 1 — Side-map (R1)
- `static unsigned char g_SideMap[HOUSE_COUNT][MAP_CELL_W*MAP_CELL_H]` +
  match-id кэш; два BFS (своя база → HOME, база врага → FAR), проходуемость
  с `Is_Bridge_Here()`.
- `StratUnitSide(house, u)`; `LLMStrategist_BasesWaterSeparated` переключается
  на side-map (`separated = !(FAR-клетка вражеской базы достижима из HOME)`).

### Фаза 2 — Запрет отзовов (R2)
- `StratUpdateHarvesterGuards`: пропуск FAR-кандидатов в пикере.
- HOLD-ветка: вычислить rush-цель до HOLD-ветки (сейчас после — перенести
  `StratFindTargetBuilding` выше), FAR-юниты → `StratOrderUnitAttackTarget`.
- `StratOrderDefend`: FAR-юниты не в GUARD_AREA на базу.

### Фаза 3 — Коммит (R3)
- Диспатч-цикл: `if (u->Mission == MISSION_ATTACK && Target_Legal(u->TarCom))
  continue;` перед MOVE-веткой.
- `g_RushSide[HOUSE_COUNT]` + сброс в `LLMStrategist_NewMatch`.

### Фаза 4 — Десант (R4)
- Фильтр land-клетки по side-map в `StratFindReachableLandingCell` + disarm-лог.

### Фаза 5 — Сборка/игра (R5)

---

## 5. Риски и открытые вопросы

| # | Риск | Митигация |
|---|---|---|
| K1 | Side-map память: HOUSE_COUNT × 9216 байт ≈ 74 КБ статически | Приемлемо (статический массив в BSS); кэш один на матч |
| K2 | Мост взорван в игре → side-map устарела | Side-map кэшируется на матч; после взрыва моста FAR-юниты всё равно не отзываются (безопасная сторона ошибки) |
| K3 | UNKNOWN-клетки считаем «переправившимися» → редкий юнит в кармане воды не вернётся домой | Приемлемо: такие юниты и сейчас бесполезны дома; логируем |
| K4 | Липкая side может выбрать неудобный фланг | Side выбирается один раз при первой rush-директиве (когда враг ещё слаб); смена — только при смене волны |
| K5 | Регрессия amphib op на island-картах (R4) | AC R4.2: FAR-клетка там достижима по воде — десант не ломается |

---

## 6. Definition of Done

1. Переправленные за реку танки ни при какой директиве/гейте не отзываются
   домой; допушивают или держат передний край до готовности волны, затем пушат
   все вместе.
2. River-карта с мостом: десант не запускается, танки идут по мосту.
3. River-карта без моста: десант disarm'нут с логом (нет выгрузки на свой берег).
4. Land-карта: нулевая регрессия.
5. DLL собрана и задеплоена; AC R1-R5 подтверждены игрой или логом.

---

## 7. Задачи для агента (после утверждения)

- [x] **T1 (R1).** Side-map + bridge-aware `LLMStrategist_BasesWaterSeparated` +
      `StratUnitSide`; кэш на матч. (bridge-aware проходуемость в `StratLandPathExists`
      — `Is_Bridge_Here()`; side-map `g_SideMap[HOUSE_COUNT][MAP_CELL_W*MAP_CELL_H]`,
      два BFS HOME/FAR, HOME wins, кэш по match id)
- [x] **T2 (R2).** Запрет отзовов: harvester guards, HOLD-ветка (с переносом
      вычисления rush-цели выше), DEFEND. (FAR/UNKNOWN-юниты пропускаются пикером
      g_HarvGuard и освобождаются из гвардов; HOLD-ветка докушивает FAR на rush-цель
      с логом `bridgehead commit - N across, pushing`; DEFEND не гвардит базу FAR)
- [x] **T3 (R3).** Диспатч-цикл: атака не перебивается MOVE; липкая side.
      (`MISSION_ATTACK` + легальный `TarCom` не идёт в MOVE к вейпоинту;
      `g_RushSide[HOUSE_COUNT]` + `g_RushSideFlipLogged`, сброс в NewMatch)
- [x] **T4 (R4).** Land-клетка только FAR; disarm-лог AmphibOp.
      (`StratAmphibLandingCellOnFarSide` в обоих поисках land-клетки;
      `StratFarShoreWaterReachable` — водный BFS от дока, кэш на матч;
      disarm в `LLMStrategist_AmphibOpArmed` + на входе `StratOrderAmphibOp`)
- [ ] **T5 (R5).** Сборка/деплой — ВЫПОЛНЕНО (DLL MD5 `6AC9CCB28B554261F2D9F20CD239E323`);
      skirmish river/land/island — следующий шаг; обновление статуса спеки после игры.

---

## Реализация (30.12.2026, утверждено «делай»)

Все правки — `REDALERT\LLMStrategist.cpp` (единственный затронутый файл).

### T1 — side-map (R1)

- `StratLandPathExists`: мосты (`CellClass::Is_Bridge_Here()`) теперь
  проходимы для суши — river-карта с мостом больше не считается
  «water separated», ground-доктрина включена, LST-оп не армится (AC R1.1).
- `enum StratSideLabel { SIDE_UNKNOWN=0, SIDE_HOME=1, SIDE_FAR=2 }`;
  `g_SideMap[HOUSE_COUNT][MAP_CELL_W*MAP_CELL_H]` (~128 КБ BSS, K1) +
  `g_SideMapMatchId` — кэш один раз на дом на матч (AC R1.3).
- `StratBuildSides`: два BFS (HOME от своей базы, FAR от базы врага), та же
  bridge-aware проходуемость, HOME wins (связанная карта = всё HOME).
  Базы не расставлены — повтор без кэша; match id 0 (до первого матча) —
  гейт выключен.
- `StratCellSide` / `StratUnitSide`: метка клетки/юнита; пока карта не
  построена — везде HOME (гейт OFF, старое поведение байт-в-байт, AC R2.3).
  Юнит на UNKNOWN-клетке (карман воды) = «переправившийся» (K3).

### T2 — ноль отзовов (R2)

- `StratUpdateHarvesterGuards`: пикер пропускает FAR/UNKNOWN-кандидатов
  (throttled-лог `HarvGuards: skipped N across-the-barrier candidate(s)`);
  уже выбранный гвард, оказавшийся за преградой после постройки side-map,
  освобождается из слота вместо марша домой.
- `StratOrderTankRush` HOLD-ветка: вычисление rush-цели/вейпоинта перенесено
  ВЫШЕ ветки; FAR-юнит не в атаке получает `MISSION_ATTACK` на rush-цель
  («допушить»), в атаке — не трогаем; домой отзываются только HOME-юниты.
  Лог `TankRush: bridgehead commit - N across, pushing` (30 с, AC R2.1).
- `StratOrderDefend`: FAR-юниты не получают `GUARD_AREA` на базу — атакуют
  приоритетную цель (база врага) либо остаются в бою.

### T3 — коммит вместо дёрганья (R3)

- Диспатч-цикл: юнит в `MISSION_ATTACK` с легальным `TarCom` не переводится
  в `MISSION_MOVE` к вейпоинту (AC R3.1).
- Липкая сторона: `g_RushSide[HOUSE_COUNT]` латчится при первой rush-директиве,
  смена стороны директивой игнорируется с логом один раз на матч
  (`attack side sticky - keeping N (directive now says W)`); сброс в
  `LLMStrategist_NewMatch` (AC R3.2).

### T4 — десант только через реальную переправу (R4)

- `StratAmphibLandingCellOnFarSide(house, x, y)`: land-клетка отклоняется, если
  хотя бы одна прилегающая стендабельная клетка HOME-side; принимается при
  хотя бы одной FAR/UNKNOWN. Гейт OFF (side-map не построена) — принимает
  (старое поведение).
- Фильтр включён в оба поиска: `StratFindAmphibShoreCell` (новый параметр
  `house`) и `StratFindReachableLandingCell` (дом от `StratHouseOf(lst)`).
- `StratFarShoreWaterReachable(house)`: водный BFS (LAND_WATER, 4-связность)
  от клетки дока + 8 соседей; есть достижимая вода с FAR/UNKNOWN стендабельной
  землёй рядом — true. Кэш на матч; «базы не расставлены» — повтор без кэша.
  River без переправы по воде → false.
- Disarm: `LLMStrategist_AmphibOpArmed` возвращает false с логом
  `AmphibOp: house=N no far-shore landing reachable - disarmed` (60 с) →
  LST не форсится (AC R4.1); тот же предикат на входе `StratOrderAmphibOp`
  (ручные LST не начинают оп) + `StratAmphibResetWaveState` (вынесён из
  waveN==0-блока дословно).
- Island-карта: вода опоясывает базы, FAR-берег достижим по воде — оп жив
  (AC R4.2, регрессия спеки 26.12 закрыта).

### T5 — сборка/деплой

- MSBuild Release|Win32 — OK (0 errors); кодировка: UTF-8 no BOM, 8007 CRLF,
  0 bare LF, 2055 кириллиц.
- RedAlert.dll MD5 `6AC9CCB28B554261F2D9F20CD239E323` (+PDB) задеплоена в
  `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\`.
- Skirmish river/land/island — следующий шаг (AC R5.2/R5.3).

### Что смотреть в логе следующего теста

1. River+мост: `Island gate: ... land_path=exists -> bases_water_separated=0`,
   десанта нет, танки идут по мосту.
2. River без моста: `AmphibOp: ... no far-shore landing reachable - disarmed`,
   LST не строятся.
3. Переправа состоялась: `TankRush: bridgehead commit - N across, pushing`,
   ни одного отзова переправленных домой ни при DEFEND, ни при «волна не
   готова»; `attack side sticky` вместо цепочки NORTH→WEST→EAST.
4. Island-карта (регресс): десант 26.12 работает как раньше.

---

*Спека написана в PLAN MODE, реализована 30.12.2026 после явного утверждения
пользователем («делай»).*
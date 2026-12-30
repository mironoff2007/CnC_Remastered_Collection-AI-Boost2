# SPEC: Водный десант ИИ — LST, погрузка танков и выгрузка у базы игрока (island maps)

- **Status:** IMPLEMENTED (26.12.2026) — код написан, DLL собрана и задеплоена; эмпирическая проверка в игре (island-карта) — следующий шаг
- **Date:** 2026-12-26
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)
- **Связанные спеки:** `2026-12-23-radar-tactic-plan-ussr.md` (навязь с useNavy/доками),
  коммит `dd714cc2` (BFS-детекция островов).

---

## 1. Цель

На картах, где базы ИИ и игрока разделены водой (island maps), ИИ должен сам
провести водную десантную операцию:

1. построить **dock** (SYRD у союзников / SPEN у СССР);
2. построить **transport (LST)**;
3. пришвартовать LST к берегу своей базы;
4. загрузить в него **танки** (боевые машины, не пехоту);
5. перевезти их через воду;
6. выгрузить у берега **базы игрока** и направить выгруженные танки к базе игрока.

Триггер — существующая детекция «bases water separated» (`dd714cc2`):
`LLMStrategist_BasesWaterSeparated(house) == true` и BFS-подтверждение, что
сухопутного пути нет.

Это закрывает пункт README («To do / wishes»: отправка MCV/юнитов в транспорт
через воду) и логически продолжает ветку островных карт: `GroundRushActive`
уже возвращает false на островах, но **морского десанта пока нет** — есть только
воздушный Chinook-дроп и naval-флот (sub/CA), который танки не везёт.

---

## 2. Что уже есть в движке (исследование, 2026-12-26)

Ключевой вывод: **двигатель полностью поддерживает выгрузку именно юнитов
(UNIT), а не только пехоты** — новая логика нужна только на уровне приказов
(AI-стратег), плюс один малый фикс в `HOUSE.CPP`.

| Механика | Где | Подтверждение |
|---|---|---|
| LST принимает passengers (в т.ч. RTTI_UNIT) | `VESSEL.CPP:1488` (`RADIO_CAN_LOAD`) | проверка `How_Many() < Max_Passengers()` + `Desired_Load_Dir(from, cell)`; нет запрета на юнитов |
| LST-док-протокол посылает passenger'у staging-клетку | `VESSEL.CPP:1530-1629` (`RADIO_DOCKING`, ветка `*this == VESSEL_TRANSPORT`) | `RADIO_NEED_TO_MOVE` → `Desired_Load_Dir` → `LST_Open_Door` → `RADIO_MOVE_HERE(staging)` → `RADIO_TETHER` → `RADIO_MOVE_HERE(transport)` |
| Юнит борется за место: `Mission_Enter` опрашивает `RADIO_DOCKING` через `ArchiveTarget` | `UNIT.CPP:4281` → `FOOT.CPP:1804-1855` | `FootClass::Mission_Enter` поллит `RADIO_DOCKING` до RASTER; тот же путь, что у пехоты к APC |
| Юнит физически садится в транспорт | `UNIT.CPP:2017-2022` (`Per_Cell_Process`) | `MISSION_ENTER` + та же клетка + NavCom → `RADIO_IM_IN` → `Attach(this)` → `Limbo()` |
| `Assign_Destination` юнита с `MISSION_ENTER` к не-зданию (транспорт) делает HELLO/DOCKING handshake | `UNIT.CPP:5358-5417` | ветка `else { techno = As_Techno(target); ... RADIO_HELLO → RADIO_DOCKING }` |
| Выгрузка пассажиров LST (в т.ч. юнитов) | `VESSEL.CPP:1832-1970` (`Mission_Unload`) | стейт-машина INITIAL_CHECK→MANEUVERING→OPENING_DOOR→UNLOADING→CLOSING_DOOR; юниты выкладываются через `Can_Enter_Cell` + `Assign_Mission(MISSION_MOVE)` |
| Посадка на борт юнита (UNIT) на земле работает через APC | `UNIT.CPP:5986-6020` (`AI_Infantry`-ветка APC) | ванильный прецедент: ИИ сам грузит пехоту в APC; аналог для юнитов — наш сценарий |
| Что может строить dock | `BDATA.CPP:440/470` (RTTI_VESSELTYPE) | SYRD и SPEN оба производят VESSELTYPE |
| LST: оба factions, 700$, Passengers=5, TechLevel=3 | `Other\rules.ini:803-813`, REDALERT.MIX `[LST]` | `Owner=allies,soviet` — работает и у СССР, и у союзников |
| Синтаксис приказа «войти в транспорт» | `LLMStrategist.cpp:3284-3317` (`StratOrderLoadPassenger`) | точный репликочный порядок: `MISSION_ENTER` → `TARGET_NONE` → `ArchiveTarget` → `Assign_Destination(tt)` → откат NavCom; сейчас написан **только для InfantryClass** |
| Триггер «нет суши» | `LLMStrategist.cpp:999-1013` (`LLMStrategist_BasesWaterSeparated`) | BFS land path к базе врага; кэшируется на матч |
| Гейт доков | `HOUSE.CPP:7622-7755` | dock ставится по `LLMDemandsDock` (useNavy) / naval-chain / `AIDetectedNavalWar` |
| Производство кораблей | `HOUSE.CPP:8946-9097` (`AI_Vessel`) | **LST НЕ строится никогда**: counter[VESSEL_TRANSPORT]=0 (team-driven), ветка 90% skip |

### 2.1 Пробелы (что придётся добавить)

1. **GAP-A (главный).** В `HouseClass::AI_Vessel` (`HOUSE.CPP:9079-9097`)
   выбор корабля идёт только по `counter[utype]` (team-типы). LST не появляется
   в `bestlist` никогда. Нужен форс производства LST под десантную операцию.
2. **GAP-B.** Нет скрипта приказа «посади танки в LST». `StratOrderLoadPassenger`
   принимает `InfantryClass*`. Нужен вариант для `UnitClass*` (или шаблон/
   перегрузка) с тем же порядком mission/destination.
3. **GAP-C.** Нет цикла десантной операции: пришвартовать → грузить → плыть →
   выгрузить → направить выгруженные танки к базе игрока.
4. **GAP-D.** На островах `AI_Vessel` вообще не вызывается «осмысленно»: 90%
   skip при `!AIDetectedNavalWar` (`HOUSE.CPP:8990`) и капы `AIMaxNavalNr` /
   `AverageEnemyVessels` (`:8981-8986`) могут заблокировать даже форс-постройку.
5. **GAP-E (риск, проверить в фазе 1).** В `UnitClass::Assign_Destination`
   (`UNIT.CPP:5349`) при переназначении цели транспорт шлёт `RADIO_OVER_OUT`
   контакту только если тот `Is_Infantry()`. Не мешает ли это стабильности
   десантников — проверить эмпирически; при необходимости расширить условие.

---

## 3. Требования

### R1 — Триггер десантной операции

**Что:** ИИ-дом запускает десантную операцию только когда:
- `LLMStrategist_BasesWaterSeparated(house) == true` (BFS: нет сухопутного пути), и
- у дома есть живой war factory (есть чем/loading-кандидатами) или уже накоплены ≥1 танк, и
- операция ещё не «завершена успешно» для этого матча (один цикл на дом, либо
  повторный цикл только после гибели всех выгруженных танков — см. R5).

**AC (R1.1).** На land-карте (bases water separated = false) ни один LST не
строится и ни один танк не получает MISSION_ENTER к LST — поведение игры не
меняется (регрессия).
**AC (R1.2).** На island-карте в `aiboost-action.log` появляется запись
`AmphibOp: house=N land-path=NONE -> amphibious op armed` ровно один раз на дом.
**AC (R1.3).** На land-карте с водой < 8% и соединёнными базами десант не
запускается даже при наличии LST (гейт строго по BFS, не по % воды).

### R2 — Постройка dock + LST

**Что:** При активном триггере (R1):
- если у дома нет доков: гарантировать постановку dock в очередь через
  существующий naval-механизм (`LLMDemandsDock`/`AI_Naval_Expansion`), приоритет
  не ниже текущего (dock-фаза 5 жёсткого ордера не ломается);
- при наличии живого дока и `Can_Build(VESSEL_TRANSPORT)` — поставить
  `BuildVessel = VESSEL_TRANSPORT` в обход team-counter и 90% skip (форс в
  `AI_Vessel`), пока не построен ≥1 LST (кап: максимум одновременно
  `min(2, MaxVessel-AIMaxNavalNr)` активных десантных LST).

**AC (R2.1).** На island-карте у ИИ появляется ≥1 LST в течение N минут после
постройки дока; в логе — `AmphibOp: house=N queued LST (force)` /
`AmphibOp: house=N LST built`.
**AC (R2.2).** LST строится И у союзников (SYRD), и у СССР (SPEN) — оба
factions в `[LST] Owner=allies,soviet`.
**AC (R2.3).** На land-карте поведение `AI_Vessel` побайтово прежнее (форс
срабатывает только под R1-гейтом).
**AC (R2.4).** Форс LST не ломает существующие капы: при `CurVessels >=
Control.MaxVessel` или `CurVessels > AIMaxNavalNr` LST не форсится (защита от
перегрузки дока).

### R3 — Пришвартовка и погрузка танков

**Что:** При активном триггере:
- найти свой док и свой свободный LST;
- выбрать кандидата-пассажиров: свои живые боевые машины
  (`StratIsCombatVehicle`: танки, БТР/APC, артиллерия и т.п.), не в бою
  (`!Target_Legal(TarCom)`), не в limbo, не уже загруженные, ближайшие к клетке
  швартовки у дока. **Пехоту напрямую в LST не сажать** (решение пользователя
  26.12: смысла нет). Пехота может переправляться только «в составе БТР»
  (пехота внутри APC, который грузится в LST как одна единица) — это
  вложенная загрузка; поддержка движком НЕ подтверждена: проверить в фазе 0.
  Если не поддерживается — пехота через воду не переправляется вообще
  (это приемлемо по решению пользователя).
- для каждого: снять с Team, `Assign_Mission(MISSION_ENTER)`, `ArchiveTarget = LST`,
  `Assign_Destination(LST)` — точный репликочный порядок из
  `StratOrderLoadPassenger` (обобщить на `UnitClass*` или сделать шаблон);
- дождаться `How_Many() >= 1` (или полноты) у LST.

**AC (R3.1).** На island-карте ≥1 танк заходит в LST (визуально: пипсы
загрузки LST > 0; лог `AmphibOp: house=N tank boarded (n/max)`).
**AC (R3.2).** Танки не «висят» рядом с LST вечно: если за T секунд после
приказа погрузка не началась — лог-диагностика (throttled) и повторная попытка
(не более N раз, затем откат статуса операции).
**AC (R3.3).** Пехота не получает приказ MISSION_ENTER к LST ни при каких
условиях; прямым грузом становятся только `StratIsCombatVehicle`-машины.
«Пехота в составе БТР» — опционально, только если фаза 0 подтвердит вложенную
загрузку; иначе пункт считается выполненным при полном отсутствии пехоты.

### R4 — Переправа и выгрузка у базы игрока

**Что:** Когда LST загружен:
- найти цель выгрузки: клетка у берега базы врага (через
  `StratGetHouseBaseCell(enemy)` / `StratFindTargetBuilding(enemy, ...)`) — та же
  логика выбора цели, что в `StratOrderTanyaDrop`;
- отдать LST `Assign_Destination(клетка у берега)` + `Assign_Mission(MISSION_MOVE)`;
- у берега (расстояние ≤ порог) отдать `Assign_Mission(MISSION_UNLOAD)` —
  ванильный `VesselClass::Mission_Unload` сам откроет двери и выложит танки;
- выгруженным танкам после высадки назначить `MISSION_ATTACK` на приоритетную
  цель врага (директива/база врага) — «направиться к базе игрока».

**AC (R4.1).** LST доплывает до берега базы игрока и выгружает ≥1 танк на сушу
(визуально; лог `AmphibOp: house=N unloaded n tanks at cell (x,y)`).
**AC (R4.2).** Выгруженные танки атакуют объекты базы игрока (в логе —
`Assign_Target` на conyard/приоритет; визуально — танки двигаются к базе).
**AC (R4.3).** Если берег у базы врага занят/непроходим — выгрузка не
блокируется вечно: стейт-машина LST re-attach'ит неудачно выгружаемого
пассажира и повторяет (существующее поведение `VESSEL.CPP:1923`); добавляется
throttled-лог, чтобы не молчать.
**AC (R4.4).** LST не уезжает/не тонет без груза: пока грузится — стоит у
берега; после выгрузки — либо возврат к своему доку (перегрузка), либо
`MISSION_GUARD` (vanilla-поведение).

### R5 — Устойчивость цикла и регрессии

**Что:**
- состояние операции — per-house массив в `LLMStrategist.cpp` (по образцу
  `g_TanyaDrop*`), сбрасывается в `LLMStrategist_NewMatch`;
- гибель LST с грузом → операция сбрасывается в «ожидание дока/LST» (повторный
  цикл), с логом;
- все новые приказы выполняются в том же цикле `StratApplyDirective`
  (или отдельный `StratOrderAmphibOp` из `LLMStrategist_HouseTick`), под
  гейтом `Rule.AIUseLLM` и `LLMStrategist_BasesWaterSeparated`;
- не ломать существующие стратегии (TANK_RUSH/TANYA_DROP/CRUISER_SIEGE и т.д.):
  десант — параллельная операция, как Chinook-дроп.

**AC (R5.1).** Смена LLM-директивы во время погрузки/переправы НЕ отменяет
начатый десант (он доводится до выгрузки).
**AC (R5.2).** Гибель LST в пути → лог `AmphibOp: house=N LST lost` и переход в
«ожидание» (новый LST строится/назначается), без зависшего состояния.
**AC (R5.3).** На land-карте ни один новый код не исполняется (гейт R1) —
нулевая регрессия существующих матчей.
**AC (R5.4).** Нет утечек/дедлоков: всё в игровом потоке, без блокировок;
per-house состояние не больше нескольких сотен байт.

### R6 — Сборка, деплой, проверка в игре

**Что:** По навыку `build-deploy-mod`: MSBuild Release|Win32 → копирование
`RedAlert.dll` в `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\` (игра
закрыта). Проверка на island-карте в skirmish против ИИ.

**AC (R6.1).** Сборка успешна (`RedAlert.vcxproj -> ...WorkshopContent\AIBoost\Data\RedAlert.dll`).
**AC (R6.2).** DLL задеплоена в папку мода (не только в репо).
**AC (R6.3).** В skirmish на island-карте: ИИ строит dock → LST → грузит ≥1 танк →
переправляет → выгружает у базы игрока → танки атакуют базу (подтверждение
пользователя или лог).

---

## 4. Дизайн (фаза-план)

### Фаза 0 — Разведка (read-only) — ЗАВЕРШЕНА 26.12
- [x] LST принимает UNIT-passengers (VESSEL.CPP:1488, 1530-1629).
- [x] Юниты садятся через MISSION_ENTER + Attach (UNIT.CPP:2017, 5358-5417).
- [x] Mission_Unload выкладывает юнитов (VESSEL.CPP:1832).
- [x] LST доступен обеим фракциям (rules.ini Owner=allies,soviet; 700$; 5 pass).
- [x] **GAP-E — НЕ ПРЕДСТАВЛЯЕТ РИСКА, фикс в UNIT.CPP:5349 НЕ НУЖЕН.**
  Условие строки: `Class->Max_Passengers() > 0 && Contact_With_Whom()->Is_Infantry()`.
  (а) Танк-груз: Max_Passengers==0 → строка не выполняется никогда;
  (б) LST — VesselClass, код в UnitClass::Assign_Destination к нему не применяется;
  (в) APC-груз: после посадки пехоты radio-контакт разорван (Limbo пассажира →
  RADIO_OVER_OUT → Radio_Off, RADIO.CPP:159/219/256) → In_Radio_Contact()==false;
  даже при срабатывании отменяется лишь PENDING-handshake с ожидающей пехотой,
  уже загруженная пехота (Limbo-цепь) не затрагивается.
- [x] **Вложенная загрузка («пехота в составе БТР») — механически поддерживается
  (подтверждено кодовым анализом; эмпирическая проверка в T6).** Passenger-API
  живёт в CargoClass (базе TechnoClass): Attach/Detach манипулируют только
  LIFO-цепь `Next` + Quantity; собственный CargoHold APC (пехота) нетронут;
  How_Many() LST считает только прямых грузков (вложенные невидимы для капа);
  Mission_Unload → Detach_Object → Unlimbo → APC выходит со своим CargoHold
  (то же состояние, что у APC, просто едущего с пассажирами). RADIO_CAN_LOAD
  RTTI-фильтр не имеет. Ограничение: пехота НЕ сажается напрямую (решение
  пользователя 26.12) — вложенность возникает только если ванильный ИИ сам
  посадил пехоту в APC до вызова десантной операции.
- [x] **Пассажирский поток юнита подтверждён:** UnitClass::Mission_Enter →
  FootClass::Mission_Enter (FOOT.CPP:1804, поллинг RADIO_DOCKING по
  Contact_With_Whom()/ArchiveTarget; при NEGATIVE → OVER_OUT + Enter_Idle_Mode
  — юнит сдаётся, поэтому скрипт приказов обязан периодически пере-приказывать);
  прибытие в клетку транспорта → UNIT.CPP:2017-2022 (RADIO_IM_IN → RADIO_ATTACH
  → Limbo + Attach).

### Фаза 1 — Форс производства LST (GAP-A/D) — `HOUSE.CPP`
- В `HouseClass::AI_Vessel`: если `LLMStrategist_AmphibOpArmed(this)` (новый
  хелпер из LLMStrategist) и есть живой док и `Can_Build(VESSEL_TRANSPORT)` и
  LST-кап не исчерпан — `BuildVessel = VESSEL_TRANSPORT; return TICKS_PER_SECOND`
  ДО команды по counter'ам (или как приоритетный override в конце).
- Гейт: `CurVessels < Control.MaxVessel && CurVessels <= AIMaxNavalNr` (R2.4).
- Лог: `AmphibOp: house=N queued LST (force)` / `LST built`.

### Фаза 2 — Скрипт приказа десанта (GAP-B/C) — `LLMStrategist.cpp`
- Новый `static void StratOrderAmphibOp(HouseClass* house, HouseClass* enemy)`:
  1. гейты (R1): `BasesWaterSeparated`, не DONE, есть док+LST или строится;
  2. найти свой LST (живой, `VESSEL_TRANSPORT`, `How_Many() < Max`);
  3. фаза LOADING: кандидаты-танки (`StratIsCombatVehicle`, не в бою, близко к
     док-клетке) → `StratOrderLoadVehicle(tank, lst)` (обобщение
     `StratOrderLoadPassenger` на `UnitClass*` — вынести тело в шаблон/
     перегрузку, сохранив поведение пехоты 1:1);
  4. фаза TRANSIT: когда `How_Many() >= 1` — цель выгрузки у берега базы врага
     (по образцу `StratOrderTanyaDrop`), `Assign_Destination` + `MISSION_MOVE`;
  5. фаза UNLOAD: у берега → `Assign_Mission(MISSION_UNLOAD)`; после
     `How_Many() == 0` — выгруженным танкам `MISSION_ATTACK` на приоритетную
     цель (или `StratOrderTankRush`-подобный приказ им);
  6. фаза DONE/RESET: цикл завершён → либо повторный LST (если есть док и
     танки), либо DONE.
- Состояние: `struct StratAmphibOpState { int phase; TARGET lst; ... }`
  per-house, сброс в `LLMStrategist_NewMatch` (добавить в существующий цикл
  `:2350-2365`).
- Вызов: из `StratApplyDirective` рядом с `StratOrderTanyaDrop` (параллельная
  операция), под гейтом R1.

### Фаза 3 — Логирование и диагностика
- `StratLogInfo` на каждый переход фазы (throttled-логи для «waiting»/«stuck»).
- Проверка GAP-E в игре; при необходимости — фикс в `UNIT.CPP:5349`.

### Фаза 4 — Сборка/деплой/игра (R6)
- MSBuild → деплой → skirmish island-карта → проверка AC R1-R6.

---

## 5. Риски и открытые вопросы

| # | Риск | Митигация |
|---|---|---|
| K1 | GAP-E: `RADIO_OVER_OUT` рвёт handshake юнита | **СНЯТ (фаза 0):** условие UNIT.CPP:5349 не срабатывает для юнитов-грузов; фикс не нужен |
| K2 | LST может быть потоплен до выгрузки | Нормально: сброс цикла (R5.2), повторная постройка |
| K3 | Дока нет/непостроима (нет воды у базы) | Существующий naval-chain (`AI_Naval_Expansion`, ore-silo chain, MCV deploy) уже решает доступ к воде; десант опирается на него |
| K4 | Форс LST отъест деньги у танков | LST дёшев (700), капы R2.4; на островах танки без десанта бесполезны |
| K5 | `AverageEnemyVessels`-кап блокирует LST | Форс-ветка идёт ДО капов (или учитывает их — решить в фазе 1; предпочтительно обход для десантного LST) |
| K6 | Ванильный Mission_Unload может застрять у непроходимого берега | Re-attach + повтор (существует); добавить лог |

---

## 6. Критерии приёмки всей спеки (Definition of Done)

1. На island-карте ИИ самостоятельно: строит dock → LST → швартуется → грузит
   танки → переправляет → выгружает у базы игрока → танки атакуют базу игрока.
2. На land-карте поведение ИИ не изменилось (нулевая регрессия).
3. DLL собрана и задеплоена в папку мода.
4. Все AC R1-R6 выполнены и подтверждены (игрой или логом).
5. Код соответствует конвенциям репо (AILog/StratLogInfo, per-house состояние,
   сброс в NewMatch, комментарии в стиле существующих AIBoost-правок).

---

## 7. Задачи для агента (после утверждения)

- [x] **T1 (R1-R3).** Фаза 0: проверить GAP-E (UNIT.CPP:5349) — выполнен: риска нет, фикс не нужен. Вложенная загрузка подтверждена кодовым анализом (эмпирическая проверка — в T6).
- [x] **T2 (R2).** `HOUSE.CPP::AI_Vessel` — форс `BuildVessel = VESSEL_TRANSPORT` под гейтом `LLMStrategist_AmphibOpArmed` + лог. Вставлено после проверки дока, ДО капов `AIMaxNavalNr`/`AverageEnemyVessels`/90%-skip (обход K5); кап 2 живых LST + `Control.MaxVessel` + `Can_Build` + `Is_Vessel_Build_Banned` + деньги.
- [x] **T3 (R3).** `LLMStrategist.cpp` — `StratOrderLoadPassenger` обобщён на `FootClass*` (на superset от `UnitClass*`: покрывает и пехоту, и юнитов; пехотный путь Chinook байт-в-байт 1:1, существующие вызовы компилируются без изменений).
- [x] **T4 (R1,R4,R5).** `LLMStrategist.cpp` — `StratOrderAmphibOp` (машина состояний MOORING→TRANSIT→UNLOAD, выводится из состояния LST каждый тик) + per-house `g_AmphibOp[HOUSE_COUNT]` + вызов из `StratApplyDirective` (параллельно, под гейтом `BasesWaterSeparated`) + сброс в `LLMStrategist_NewMatch`. Хелперы: `StratAmphibCellTankStandable`, `StratFindAmphibShoreCell`, `StratAmphibLstAtShore`, `StratAmphibLoadLST`, `StratAmphibOrderDischargedToAttack`. Догрузка завершается до отплытия (иначе `VesselClass::Assign_Destination` рвёт handshake — VESSEL.CPP:2001-2008); `StratOrderTankRush` больше не дёргает танки в `MISSION_ENTER`.
- [x] **T5 (R5).** Логирование через `StratLogInfo`: stuck-loading (30 s), sailing-with-partial-load (freeze-window 25 s), force-build LST (AILog в HOUSE.CPP).
- [~] **T6 (R6).** Сборка (MSBuild Release|Win32) — УСПЕШНО; деплой в `...\Mods\Red_Alert\AIBoost2\Data\` — ВЫПОЛНЕН (DLL+PDB, время/size сверены). **Осталось:** проверка в игре на island-карте (AC R1-R6, эмпирически вложенная загрузка «пехота в БТР»).
- [x] **T7.** Обновить статус спеки и README (закрыть пункт to-do).

---

*Спека написана в PLAN MODE. Реализация начнётся только после явного утверждения
пользователем ("approved"/"proceed").*
---

## Decision log - 29.12.2026 round 3 (build 9323b78b): gather dead-handshake fixes

User feedback on 9cc2290f: "высаживаются, но тупят" - discharge fast (confirmed
fixed), GATHER still slow. Evidence: aiboost-transport.log 29.12 09:56-10:11.

Root causes found (engine-verified):

1. NavCom zombie at home: VESSEL.CPP:1535 answers RADIO_NEGATIVE to every
   boarding poll while IsDriving || Target_Legal(NavCom); the engine clears
   NavCom only on an exact cell pass (DRIVE.CPP:862-864) and
   VesselClass::Enter_Idle_Mode keeps a MOVE order alive while NavCom is legal
   (VESSEL.CPP:1418-1419). Log: home crafts homeDist=0 navcomLegal=1 while
   22 boarders flap and cargo freezes (attempts 8-10, "entering 0").
   Fix: StratAmphibGatherGate BOARD path pins the craft
   (Assign_Destination(TARGET_NONE)) - runs even during the 8 s reposition
   grace (the LoadLST clear is grace-gated).

2. Relocate ping-pong: (41,70)<->(42,70), (32,67)<->(32,68), (40,63)<->(41,63)
   swapped forever - the spread rule only checks OTHER craft distance, so the
   cell a craft was pushed out of stays "free" and the nearest-cell pick walks
   it back. Fix: exclude previous origin/destination cells (st.relocFromT /
   st.relocToT), cap 3 relocations per craft per gather (st.relocN), reset on
   commit/release/wave-loss.

3. Reposition churn: all boarders (incl. the mid-docking radio partner) were
   moved to MISSION_MOVE every ~35 s and piled onto one cell (old crowding
   count only saw same-LST ENTER boarders). Fix: skip the craft's current
   radio partner; count EVERY unit on the candidate approach cell.

4. Diagnostics: wave-idle log now dumps per-LST free/navcomLegal/mission/cargo
   to pinpoint any remaining "orders flow but entering 0".

Verified: build Release Win32 OK, DLL+PDB deployed to AIBoost2\Data,
MD5 DD6E2E71B429707FE1709D8743852424 (build == mod folder), committed
source-only 9323b78b, pushed origin/lmstudio. Pending: user retest on island
map - expect FULL 40/40 well under the 240 s cap, no slot ping-pong in
aiboost-transport.log.


---

## Decision log - 29.12.2026 round 4 (build f2871e70): Soviet-side LST gate

User feedback: the USSR AI built zero transports. Evidence:
aiboost-action.log 29.12 10:52-10:57 (AI house=13 faction=USSR, island map):
bases_water_separated=1, useNavy=use_navy, SPEN (sub pen) queued 10:53:47 and
producing VESSEL=SS by 10:53:55 - but zero force-building LST / VESSEL=TRAN
lines.

Root cause: LLMStrategist_AmphibOpArmed (dock check) and StratOrderAmphibOp
(mooring anchor) only accepted STRUCT_SHIP_YARD. Allies build a shipyard,
Soviets build a sub pen (STRUCT_SUB_PEN) - so the entire LST pipeline was
invisible to the Soviet house. The engine itself is faction-neutral here:
Can_Build returns true for AI houses (HOUSE.CPP:895), Has_Live_Producer and
the generic BUILDING.CPP factory path treat both docks as RTTI_VESSELTYPE
producers, and HOUSE.CPP already pairs them (AI_Vessel BQuantity check,
naval_dock_type = soviet ? SUB_PEN : SHIP_YARD).

Fix: new StratFindNavalDock() (shipyard OR sub pen) used by the force-build
gate and by StratOrderAmphibOp's dock anchor.

Verified: build Release Win32 OK, DLL+PDB deployed to AIBoost2\Data, MD5
1313EF1B897CCD67776BC3D6F86FEFA6 (build == mod folder), committed source-only
f2871e70, pushed origin/lmstudio. Pending: user retest as USSR - expect
force-building LST lines in aiboost-action.log once the sub pen is up, then
the normal gather/commit/discharge cycle in aiboost-transport.log.

---

## Decision log - 29.12.2026 round 5 (build 48abd2ef): unload/gather diagnostics + 3-tier spread

User feedback on f2871e70: "плохо грузит, не высаживает" - the 11:45 test
loaded only 20/30 in 240 s and ordered UNLOAD repeatedly without ever
discharging cargo. Evidence: aiboost-transport.log 11:41-11:45.

Analysis (engine-verified):

1. UNLOAD splits into two distinct stalls:
   - Mode A (LSTs at (17,63)/(17,65)/(19,65): mission stays UNLOAD(15),
     cargo never drops): Mission_Unload UNLOADING detaches a passenger,
     finds NO placeable adjacent cell and re-attaches it - Status stays
     UNLOADING because the CLOSING_DOOR transition is commented out
     (VESSEL.CPP:1923-1937,1936) -> infinite re-attach flap while the
     landing cells are contested.
   - Mode B (LSTs at (16,63)/(20,63): snap back to GUARD(5), re-ordered
     every 1-3 s, queue=-1): Commence only runs when !IsDriving &&
     Is_Door_Closed() (VESSEL.CPP:654/720) and Is_Door_Closed() is strictly
     IS_CLOSED - a door left mid-cycle or a craft still driving freezes the
     queued UNLOAD while we re-order.
   - RULED OUT: zombie flip via Take_Damage (MissionControlClass::
     Read_INI has no caller -> IsNoThreat=false everywhere) and the
     FootClass Enter_Idle_Mode calls (only inside Mission_Move/Capture/
     Attack handlers, never while Mission==UNLOAD).

2. Loading: cargo trickled 0->2->10->19->20 while boarders dwindled
   18->10->1->0 and 760 orders were issued with entering == 0 at every
   sample. The idle dump (pos/navcomLegal/mission/cargo) cannot say WHY
   boarders drop out. Engine facts established: navcomLegal=0 actually
   PASSES the RADIO_DOCKING gate (NEGATIVE only when IsDriving ||
   Target_Legal(NavCom), VESSEL.CPP:1535); the tank-side RADIO_OVER_OUT
   handler does NOT drop ENTER (UNIT.CPP:1126-1131); the only engine
   give-up is FOOT.CPP:1827 (DOCKING != ROGER && !IsTethered).

3. Stacking: real positions show distance-1 sister stacks that VIOLATE the
   >=2 spread rule via its nearest fallback - home (35,69)+(35,70) and
   landing (16,63)+(17,63). Stacked craft contest the same
   Desired_Load_Dir staging cells: at home every boarder gets OVER_OUT
   (VESSEL.CPP:1595), at landing the discharge placement flaps (Mode A).

Fixes:
- Per-LST 5 s UNLOAD-state engine dump (committed phase): mission/queue/
  status/drive/rot/door 4-state/radio/freeCell/navcomLegal/team - one run
  splits Mode A (status=UNLOADING, freeCell=0) from Mode B (door states
  blocking Commence).
- Force-close a stray open door before ordering UNLOAD (Mission !=
  UNLOAD only) and hold the order while IsDriving.
- Per-LST 5 s GATHER-state engine dump: gate verdict, mission/queue/
  drive/rot, door states, navcomLegal, radio partner (rtti/mission/
  tethered), entering count toward THIS LST, Desired_Load_Dir cell for the
  nearest board candidate (freeCell), homeDist/atShore.
- Three-tier spread (>=3 -> >=2 -> nearest) for the home mooring pool AND
  the landing spots; narrow coves keep the old nearest fallback.

Verified: build Release Win32 OK, DLL+PDB deployed to AIBoost2\Data, MD5
5878C372E3699806B7EF0C111FA3FD76 (build == mod folder), committed
source-only 48abd2ef, pushed origin/lmstudio. Pending: user retest -
expect GATHER-state/UNLOAD-state dump lines pinpointing any remaining
stall, no distance-1 stacks in the commit/landing lines, FULL load well
under the 240 s cap and "wave discharged" with cargo -> 0.

## Decision log - 29.12.2026 round 6: serial per-craft boarding pipeline + forced beach radio release

User feedback on the 29.12 T33796 session: "все равно не очень высаживаются
танки, не до конца грузятся" - evidence (aiboost-transport.log): 3 LSTs
(target=3), cargo frozen 4/15 with 613 board orders, PARTIAL commit
14:01:59; LST(18,63) unload flap cargo 1->2 with mission=GUARD;
"stale radio contact released (partner mission=7)" every ~6 s during GATHER.

Root causes (engine-verified):

1. Loading: the engine coordinates only ONE docking tank at a time - its
   radio partner - and answers every other polling tank with a "standby"
   ROGER (VESSEL.CPP:1546-1570). The old scheme ordered ENTER to EVERY
   candidate up to freeSlots -> contact races, breaker/reposition churn. An
   ENTER issued while the tank is still driving far from the craft also
   aborts (VESSEL.CPP:1614-1619 answers anything but RADIO_YEA_NOW_WHAT
   with RADIO_OVER_OUT).
2. Unloading: Mission_Unload returns early while In_Radio_Contact
   (VESSEL.CPP:1890), and each discharge leaves the LST tethered to the
   discharged tank via RADIO_HELLO/RADIO_TETHER (VESSEL.CPP:1909-1910) ->
   one tank per radio cycle, GUARD<->UNLOAD flap.

Fixes:
- Serial per-craft pipeline (StratAmphibLoadLST rewrite + new
  StratAmphibApproachCell): finish the committed boarder first (its radio
  partner, or the nearest ENTER tank targeting the craft) - stage it via
  MOVE to a free adjacent approach cell when > 2 cells away; only when NO
  boarder is committed, designate the single nearest eligible tank (stage
  when > 2 cells away, ENTER when adjacent). A tank already walking to an
  approach cell (NavCom within 1 cell) holds the slot. Crafts still fill in
  parallel with their sisters, but each craft carries exactly ONE tank in
  the docking pipeline - no contact races, no reposition churn.
- StratAmphibApproachCell: 8-dir scan for a free tank-standable cell
  adjacent to the craft, preferring the side with the fewest units.
- Forced beach release: StratAmphibBreakStaleContact(house, lst, beach) -
  beach = waveCommitted && cargo > 0 (TRANSIT/UNLOAD on the enemy bank)
  forces RADIO_OVER_OUT every tick (log deduped 5 s) so the next discharge
  unblocks immediately. Near home a legit ENTER partner stays valid (an
  empty craft re-boards stragglers there) and only stale contacts are cut.
- Wave-machine boarder count now includes staged tanks (MISSION_MOVE with
  NavCom within 1 cell of any wave LST) so the 60 s stall window does not
  fire while the serial pipeline is still walking the designated tank in.

Decisions:
- SKIPPED the planned homeDist <= 2 guard on the LoadLST call in the
  committed cargo <= 0 branch: StratAmphibGatherGate already returns SAIL
  on the enemy bank when homeDist > 3, so an empty craft never gets BOARD
  there; the guard would be redundant on normal maps and would partially
  regress the 28.12 "board from 3 cells" pin feature. The gate call itself
  is kept (it issues the sail-home MOVE).
- Manual insertion sort preserved (std::sort broken in this TU - ambiguous
  game-wide swap via ADL). Infantry never boards (26.12 user decision).

Verified: encoding intact (UTF-8 no BOM, 7187 CRLF, 0 bare LF, 1934
Cyrillic chars), build Release Win32 OK, DLL+PDB deployed to AIBoost2\Data
with hash match. Pending: user retest - loading reaches FULL cargo with one
tank docking at a time; unloading shows steady cargo decrease with no
GUARD<->UNLOAD flap and no beach re-boarding.

## Round 7 (29.12.2026): unload-flip diagnostics - commit 97820044

Round-6 test (19:25-19:30) failed: loading reached only 5/15 at PARTIAL
commit and UNLOAD orders never stuck - mission flipped 15->5 within 1-2 s.
Full static analysis of the engine could not explain the stable state
observed after each order (mission=5 queue=-1 cargo=2 door closed
freeCell=1): Mission_Unload's two GUARD paths both require How_Many()==0
(VESSEL.CPP:1857/1954), and with fresh cargo=2 + freeCell=1 the INITIAL_CHECK
must progress to MANEUVERING. All remaining candidate mechanisms were ruled
out statically: VesselClass::Receive_Message assigns no GUARD (only RETURN);
IsALoaner is set only by retreat/reinforcement code (not our LSTs);
Mission_Unload is virtual and dispatches to VesselClass correctly; no direct
`Mission = MISSION_GUARD` assignment exists anywhere. Static analysis is
exhausted - the contradiction can only be resolved with runtime data.

Round 7 therefore ships diagnostics only (no behavioral fix yet):
- Unique LST `ID` in commit lines, GATHER-state dumps, breaker-release lines
  and both UNLOAD order lines, so stacked LSTs and force-built LSTs can be
  told apart across the whole log.
- Per-tick enriched order snapshot: Height, Strength, Status, full door
  cycle state, IsRotating, partner (rtti/mission/tethered) via
  Contact_With_Whom, freeCell, NavCom coords. Height/Strength rule out the
  MissionClass::AI early-return (MISSION.CPP:221) and Strength gate;
  door/rot show whether the VesselClass::AI Commence gate could fire.
- Post-order confirmation line logged IMMEDIATELY after
  Assign_Mission(MISSION_UNLOAD): if queue does not read 15 there, the
  overwrite happens inside our own tick (not the engine's).
- Per-craft CARGO-CHANGE tracker (seenCargo/seenWho + orderedUnloadMs in
  StratAmphibOpState, committed phase only): logs EVERY How_Many() change
  per LST, catching a transient 2->0->2 discharge+re-board that the 5 s
  dump window would miss. seenWho re-baselines silently when the wave
  churns (LST dies / force-built shifts indices).

Decisions:
- Diagnostics-only round: no behavior change, so the next test isolates the
  flip mechanism instead of mixing fixes with measurements.
- Breaker left as-is (force OVER_OUT every tick on beach) - the round-6
  log shows the discharged partner signature at 19:30:01, i.e. discharge
  DOES run at least once; the breaker is not the blocker.
- Pending fixes for round 8, gated on the new log: (a) leave ENTER partners
  alone in the committed branch, never re-assign a radio-contact tank;
  (b) gate unload on fresh How_Many() > 0, empty committed LSTs sail home;
  (c) approach-cell exclusion for stacked LSTs; (d) breaker tweak if the
  log shows it hurting.

Verified: encoding intact (UTF-8 no BOM, 7249 CRLF, 0 bare LF, 1934
Cyrillic chars), build Release Win32 OK, DLL+PDB deployed to
AIBoost2\Data with MD5 match (832FC8FB022F9E62DF186DFAF4DABE61), committed
97820044 on lmstudio (not pushed). Pending: user retest - aiboost-transport.log
must show CARGO-CHANGE lines and the post-order queue confirmation for every
UNLOAD order.

---

## Round 8 (29.12.2026, 21:15 test) - root cause CONFIRMED, fixes shipped

User complaints (21:21): `не загружает следующую волну, танков огромное
количество. иногда транспорт друг на друга встает. транспорт не добавляется`.

### Root cause 1 - cargo[] / wave[] order divergence (THE flip + stall)

cargo[] is filled in Vessels-heap (ActivePointers) order at collection, but the
wave insertion sort reorders ONLY wave[] by target. Heap order diverges from ID
order after any LST destruction + rebuild (freed ID slot recycled, new craft
APPENDED to ActivePointers). Every consumer of cargo[w] then reads the WRONG
craft's How_Many().

Log proof (21:19:34-21:21:46): id=2 at (17,63), door CLOSED, mission=5,
queue=15 - ordered UNLOAD every 1-2 s for 90+ s. Impossible CARGO-CHANGE drops
(5->2->1 with door closed) - only id=4 2->0 mission=15 door(open=1) is a legit
discharge. The sum of cargo[] is permutation-invariant (10/15 was correct), so
only per-craft attribution was wrong.

Two failure modes from the same divergence:
- EMPTY craft misread as loaded -> ordered UNLOAD -> Mission_Unload INITIAL_CHECK
  (VESSEL.CPP:1850-1860, How_Many()==0 -> Assign_Mission(GUARD)) flips to GUARD
  without opening the door. The "UNLOAD flip".
- Misattributed cargo made a craft read FULL (cargo=5, freeSlots=0) ->
  StratAmphibLoadLST early-out -> ZERO board orders while candidates stood
  adjacent (candDist=1, entering=0, radio=0 for 60+ s). The boarding stall /
  "не загружает следующую волну".

FIX (a): lockstep sort - cargo[] travels with wave[] inside the insertion sort
("round 8 - CRITICAL FIX" at the sort loop). All sorting stays manual insertion
sort (std::sort's swap() is an ambiguous game-wide ADL overload in this TU).

### Root cause 2 - staged tank holds the serial-pipeline slot forever

A staged tank (MISSION_MOVE, NavCom within 1 of the LST) holds the craft's
serial-pipeline slot. StratAmphibApproachCell used to return the least-contested
cell even when EVERY standable side was occupied (bestCount > 0); a tank sent
there can never arrive (the engine keeps NavCom set while it is blocked), so the
slot never frees. Secondary deadlock confirmed by the 21:16-21:18 log.

FIX (e):
- StratAmphibApproachCell returns 0 when bestCount > 0 (every side occupied)
  instead of staging onto an occupied cell.
- StratAmphibLoadLST staged-slot scan: if the staged tank's NavCom cell is
  occupied by another unit, clear its NavCom (Assign_Destination(TARGET_NONE))
  and continue - frees the slot, tank re-designated next tick. Same escape in
  the committed-pax staging branch (NavCom-within-1 "staging walk under way"
  early-out).
- StratAmphibRepositionBoarders: bestCount > 0 -> leave the order alone.

### FIX (b) - queued UNLOAD never overwritten by MOVE

Both sail-branch re-destine guards (Assign_Destination/Assign_Mission(MISSION_MOVE)
and the 10 s stall branch) now also require lst->MissionQueue != MISSION_UNLOAD,
so a queued UNLOAD is never clobbered by MOVE (round-7 log: UNLOAD ordered every
1-2 s, yet dumps showed mission=5 queue=-1).

### FIX (c) - committed-wave cargo-stall rescue

The release gate requires EVERY craft empty (allEmpty); one craft stuck on the
enemy bank with cargo > 0 blocks the release forever and the NEXT wave never
loads. New rescue: if a craft is within 2 cells of st.landing and the wave's
total cargo has not moved for 90 s, force the release anyway (stranded tanks
ordered to attack, craft sails home to reload). rescueCargo / rescueSinceMs in
StratAmphibOpState; window only counts after arrival (reset while in transit),
re-baselined at commit. SKIPPED the planned homeDist <= 2 guard on the
committed cargo<=0 LoadLST branch - StratAmphibGatherGate already returns SAIL
on the enemy bank.

### Item (f) - production gate: WHY zero LST builds (diagnostics shipped)

Log evidence (21:15 session, house=13 USSR):
- 21:15:30.734 force-building LST (live=2, target=3) - the ONLY one all session;
  money=1682 at that moment.
- 21:15:31.321 Production_Begun: UNIT=3TNK - the tank doctrine spent the money.
- AI_Building trace shows credits=1 for the rest of the session (money=150/1294
  blips); ZERO `Production_Begun: VESSEL` lines for 6.5 min while 70+ combat
  vehicles stranded (want=8, live=3).
- id=5 already existed at 21:15:49 (pre-placed / limbo-exit), so the 21:15:30
  order NEVER produced a craft.

Mechanism: the sub pen only starts production when Available_Money() > 10
(BUILDING.CPP:6502) and Factory->Start() needs Available_Money() >=
Cost_Per_Tick() (FACTORY.CPP:444). With credits=1 the dock never even attempts;
the tank/structure doctrine (AI_Unit 3TNK + AI_Building WEAP/PROC) consumes
every credit before the dock can save up. BuildVessel stays VESSEL_TRANSPORT
(the watchdog only clears it when no live producer exists), so the order is not
lost - it just starves. MaxVessel=16 (Rule.VesselMax/6), not the blocker;
armed=true (live=3 != 0, conditional-defer branch not taken); no build ban.

Decision: diagnostics-only this round. Throttled 30 s per-house
`LST prod state` dump in HouseClass::AI_Vessel (BEFORE the BuildVessel
early-out - a dock stuck on another build is a prime suspect): live/want/armed/
banned/buildVessel/inProd/ships/subs/vessels/MaxVessel/canBuild/money/cost.
Next test pinpoints the starving condition; an economy fix (reserve money for
the op when armed) is a separate decision for round 9.

### Stacking ("иногда транспорт друг на друга встает")

Round-7 session shows NO stacking (3 LSTs at distinct cells (79,64)/(82,62)/
(83,66)); mooring uses slotUsed (no dupes), relocate keeps >= 2 separation,
landing spread uses spotUsed. The 19:29:43 stacking (LST#1/LST#2 both (79,64))
predates the round-7 spread code. Residual risk only via the documented
fallbacks ("too few cells: share st.landing", "more LSTs than pool slots: share
slot 0") - accepted, no code change.

### Verified

Encoding intact both files (LLMStrategist.cpp: UTF-8 no BOM, 7362 CRLF, 0 bare
LF, 2032 Cyrillic; HOUSE.CPP: 13321 CRLF, 0 bare LF, 912 Cyrillic), build
Release Win32 OK, DLL+PDB deployed to AIBoost2\Data with MD5 match
(RedAlert.dll B6D4A71FBFDE6F009C0CF7F8E28A8CC8), committed on lmstudio (not
pushed). Pending: user retest - transport log must show (1) per-craft cargo
attribution consistent with doors/missions, (2) board orders while candidates
stand adjacent, (3) LST prod state dumps naming the production blocker.

---

## Round 9 (29.12.2026, 22:45 test) - slot ownership + production deadlock

User: `опять затык` / `два транспорта отошли, третий не загружается`.
22:45-22:48 session (round-8 DLL): id=2 (83,66) filled 0->5 fine; id=4 (82,62)
frozen at cargo=4/5 and id=5 (84,62) at cargo=1/5 for 2 min - 231 board orders
issued, entering=0 / radio=0 in EVERY dump, candDist constant 3/5, 46 clean
tanks idle. Zero commits all session.

### Root cause 1 - cross-craft slot hold (the frozen third LST)

The staged-slot scan held a craft's serial-pipeline slot on ANY house MOVE
walker with NavCom within 1 of it. id=4 and id=5 moored 2 cells apart
((82,62)/(84,62)) and SHARE the adjacency ring - cell (83,62) is within 1 of
both. id=4's staged walker held id=5's slot (and vice versa): neither
designated again while a sister filled. The wave-level 30 s stall watchdog
never fired because id=2's cargo increases masked the freeze (wave-total
window, not per-craft).

FIX: per-slot ownership - stagedT[w]/stagedMs[w] in StratAmphibOpState record
the tank THIS craft designated (both designation branches: committed-boarder
re-stage and far-candidate MOVE). The scan only holds for stagedT[w]; stale
records dropped on fall-through. Staged walkers (MOVE + NavCom within 1 of ANY
wave craft) are excluded from StratAmphibIsBoardCandidate - no cross-craft
re-designation churn.

### Root cause 1b - blocked walker holds the slot forever

The engine keeps a blocked walker's NavCom set forever (round-8 finding); the
occupancy escape only fired when the approach CELL was taken. A walker jammed
by terrain / a moving crowd held its craft's slot with zero orders. FIX: 20 s
staged-tank timeout - NavCom cleared, slot freed, tank re-designated from its
current cell (logged: `staged tank blocked 20 s`). Known residual: if the
approach cell is truly unreachable, nearest-first re-picks the same tank every
20 s - visible in the log now; round 10 can add per-tank fail memory or a
craft relocate if the line repeats.

### Root cause 2 - LST production deadlock (the selectors)

Prod-state diagnostics (22:45 session): buildVessel=3 armed, inProd=0,
money=1063-3014, cost=700, canBuild=1, subs=1, ships=0 - and ZERO
Production_Begun: VESSEL all session. Mechanism: the sub pen only starts
production when AIThisIsPrimaryFactory (BUILDING.CPP:6502), which the
"Primary stuff" loop sets ONLY for the dock whose index ==
AICurrentSelectedSubPen/ShipYard. Both selectors START AT 0 and advance ONLY
in AI_Vessel's non-forced tail - which the BuildVessel early-out (HOUSE.CPP
L9060) skips forever once the force-build order is armed. Island maps starve
the tail anyway (90 % naval-war skip / AIMaxNavalNr / AverageEnemyVessels
gates). With selectors=0 NO dock was primary -> the armed order starved with
money to burn. (The round-8 bankruptcy hypothesis was wrong for this session:
money was plentiful; FactoryClass::Set has no rules gate - Create_One_Of only.)

FIX: clamp both selectors into [1, live count] the moment the order is armed
(force-build branch) so the first dock is primary immediately; the tail's
rotation still cycles them normally once the order clears. Prod-state dump now
carries selSub=%d/%d selYard=%d/%d - a repeat starvation shows the selector
state directly.

### Stacking note

id=4+id=5 sat ON THE SAME CELL (79,64) 22:45:43-22:46:26 (vessels do not
collide in RA, so it is legal but ugly); resolved itself via the relocate
(22:46:31: (82,62)/(84,62) distinct). The mooring spread still avoids rest
stacks; transient pass-through overlap accepted.

### Verified

Encoding intact (LLMStrategist.cpp: UTF-8 no BOM, 7442 CRLF, 0 bare LF, 2032
Cyrillic; HOUSE.CPP: 13352 CRLF, 0 bare LF, 934 Cyrillic incl. the quoted
complaint), build Release Win32 OK, DLL+PDB deployed (RedAlert.dll
58B4892100644BBFAEDA98C0C03A8D26), committed 64d8f199 on lmstudio (not
pushed). Next test must show: (1) each LST designates its OWN walker (no
cross-hold: id=5-style freezes gone), (2) `staged tank blocked 20 s` lines
only for genuinely jammed cells, (3) Production_Begun: VESSEL within ~2 min of
force-building with selSub=1/N.

---

## Round 10 (30.12.2026) — production clamp relocation + reload-freeze escape + telemetry

### Test (23:38–23:43 session, round-9 DLL `58B4892100644BBFAEDA98C0C03A8D26`)

- Wave loaded: 3 LSTs, cargo 5/4/2; PARTIAL commit 23:39:55; discharged at
  (17,63)/(20,63)/(23,63) 23:40:10–16; fleet home 23:40:36. Discharge + return
  home work.
- Reload freeze 23:40:48→23:42:57 (2+ min): 259 board orders but
  `entering=0`/`radio=0`/`cargo=0` constant - NO tank survived as
  MISSION_ENTER even one tick; no MOVE walkers near the craft, no 20 s
  blocked lines, no stale-contact lines, no radio contact.
- Production: ZERO `Production_Begun: VESSEL` all session; `selSub=0/1`
  constant; `buildVessel=3` armed with canBuild=1, cost=700, money up to
  2442; 245× `Production_Begun: UNIT=3TNK` (the +74 unit surge was genuine
  production, not a leak). No 4th LST.

### Root cause 1 — the round-9 clamp sat AFTER the early-out

The clamp lived inside the force-build block, which sits AFTER the
`BuildVessel != VESSEL_NONE` early return (HOUSE.CPP:9118). Once an order is
armed (buildVessel=3) AI_Vessel returns every tick BEFORE the clamp runs →
selSub stays 0 → no dock matches AIThisIsPrimaryFactory (1-based index match,
BUILDING.CPP:6463-6471, gate :6502) → the armed order starves with money to
burn. FIX: the clamp now runs BEFORE the early return, every tick while
`liveT < wantT && LLMStrategist_AmphibOpArmed` (HOUSE.CPP:9084-9093); the
round-9 in-block clamp stays as the second line.

### Root cause 2 — reload freeze: static analysis exhausted → telemetry + escape

The engine boarding path was verified sound end-to-end: Commence promotes
queued ENTER for stopped tanks (door-closed gate passes - tank doors are born
closed, DOOR.CPP:60), UnitClass::Assign_Destination sets NavCom for GUARD
tanks, VesselClass RADIO_DOCKING returns ROGER to a new partner against an
empty stationary LST (VESSEL.CPP:1546-1562), TeamClass::Remove is immediate
(TEAM.CPP:1050), everything runs on the game thread
(LLMStrategist_HouseTick:7440). Ruled out: team interference, mission
override (DRIVE.CPP:1129-1246 is movement-collisions only), stale-contact
misclassification (no stale-contact lines in the freeze window), bad geometry
(GATHER dump `freeCell=1` at BOTH the working and the frozen mooring). The
freeze is statically unexplainable - round 10 instruments it and adds a
bounded escape:

1. **Designation read-back** (StratAmphibLoadLST, 10 s/craft):
   `designate tank id=N ... -> tank mission=%d queue=%d navcomLegal=%d
   radio=%d lstRadio=%d` right after the order (both the MOVE-staging and the
   direct-ENTER paths) - separates "the order never took" from "the order
   took but the engine / a sibling AI ate it".
2. **ncFree release log**: the approach-cell release now logs the occupant
   id/rtti (it was silent during the 23:38 freeze while orders re-flowed).
3. **cargo=0 escape window**: orders flowing + cargo 0 + boarders 0 for 45 s
   → force-relocate every craft to a fresh spread mooring slot (the enRoute>0
   guard inside StratAmphibRelocateStuckLSTs can NEVER fire during a freeze -
   no tank is in ENTER - hence the new `force` flag); still empty at 120 s →
   commit EMPTY (`committed EMPTY (reload stalled 120 s)`). The window
   disarms on any cargo gain or boarder walking; the relocation is one shot
   per gather.
4. **Empty-wave release arrival gate**: the release gate is cargo-only - an
   EMPTY commit would release on the VERY tick it commits (allEmpty is
   already true at zero cargo), the fleet would never sail and the op would
   reset-loop. Release now requires a craft within 8 of the landing for an
   empty wave; normal waves (cargo > 0, empty only after discharging AT the
   landing) are unaffected.
5. **Foreign NavCom cleared before ENTER** (StratOrderLoadPassenger): a tank
   walking under a ground-directive order only QUEUES the ENTER - Commence
   promotes it once the tank STOPS (UNIT.CPP:441/583), so a tank that never
   stops never boards. NavCom cleared → tank halts → queue promotes.
6. **Stale-contact breaker accepts queued ENTER** (MissionQueue == ENTER):
   mid-promotion tanks (Mission=GUARD, queue=ENTER, contact already
   established at order time) were classified stale and RADIO_OVER_OUT'ed.
   PREVENTIVE - not the confirmed freeze cause (no stale-contact lines were
   logged during the freeze window); it closes a latent order-churn hole.
7. **Staged-tracker hygiene**: stagedT/stagedMs/stagedLogMs are now cleared
   on commit AND discharge reset - the round-9 trackers survived every wave
   reset, so a tank staged for the previous wave kept a slot record into the
   reload gather (stale slot blocked fresh designation until the 20 s timer).

### Verified

Encoding intact (LLMStrategist.cpp: UTF-8 no BOM, 7607 CRLF, 0 bare LF, 2055
Cyrillic; HOUSE.CPP: 13415 CRLF, 0 bare LF, 934 Cyrillic), build Release
Win32 OK, DLL+PDB deployed (RedAlert.dll MD5
`F03310F3593B7CC3A44D7DCEDC0D8534`), committed `01795b61` on lmstudio (not
pushed). Next test must show: (1) `Production_Begun: VESSEL` within ~2 min
of force-building with selSub=1/N (the 4th LST appears), (2) designation
read-back lines exposing the freeze state (which field is wrong right after
the order), (3) if the freeze persists: the 45 s `reload freeze escape`
relocation + 120 s `committed EMPTY` cycle instead of an endless freeze,
(4) no cross-craft slot hold.

## Round 11 (30.12.2026) - amphib boarder ownership predicate

### Test evidence (09:20-09:24, island map, TANYA_DROP / AIR_STRIKE directive)
- 6 LSTs froze at 0-2/5 cargo while the 10 s designation read-back repeated
  the SAME tank ids with 	ank mission=10 queue=7 navcomLegal=0 radio=1
  lstRadio=1 (GUARD_AREA mission with ENTER only QUEUED).
- The one tank that DID board (id=66) was in mission=14 (HUNT) with
  queue=7 radio=1 at dist=1.
- TANK_RUSH / DEFEND were never applied in that session, so the strategist
  ground sweeps were not involved: the only tank churn under TANYA_DROP /
  AIR_STRIKE is the vanilla tank loop of HouseClass::AI_Attack
  (HOUSE.CPP:6632, runs whenever !llmOwnsVehicles).

### Root cause
- LLMStrategist_IsAmphibBoarder (round-10 predicate) returned true only
  for Mission == MISSION_ENTER with ArchiveTarget on an own LST.
- A tank whose mission is GUARD_AREA gets Assign_Mission(MISSION_ENTER)
  QUEUED only (MISSION.CPP:385: queue when Mission != order). Commence()
  promotes the queue only when the unit STOPS (UNIT.CPP:441/583:
  !IsDumping && !IsDriving && Is_Door_Closed()).
- Every AI_Attack cycle vanilla ran u->Scatter(false,true,true) (random
  NavCom + Start_Of_Move) and for GUARD_AREA tanks also the 40% guard
  shuffle ArchiveTarget = Where_To_Go(u) (HOUSE.CPP:6657/6718-6722). The
  predicate did not match them, so they were scattered/shuffled forever,
  never stopped, the ENTER queue never promoted and the radio handshake
  never tethered. The HUNT tank only escaped by timing luck.
- Same blind spot in the strategist sweeps: harvester-guard picker /
  order loop, TankRush readyCount / HOLD / wave loops and Defend skipped
  only Mission == ENTER, so a queued-ENTER / staged walker could be
  re-ordered GUARD_AREA / MOVE / ATTACK over the op.

### Fix (LLMStrategist.cpp)
- LLMStrategist_IsAmphibBoarder(u) now also owns:
  * Mission == ENTER || MissionQueue == ENTER;
  * radio contact with one of our wave LSTs (handshake running);
  * MOVE / queued MOVE with a legal NavCom within 1 cell of a wave LST
    (staged walker);
  * Mission == MOVE && !Target_Legal(NavCom) (arrived walker between
    Commence and the next op tick).
  Gate kept: own non-human AI house, Rule.AIUseLLM,
  LLMStrategist_BasesWaterSeparated(house).
- Ground sweeps now skip LLMStrategist_IsAmphibBoarder:
  HarvGuard picker + order loop (a released guard frees its slot),
  TankRush readyCount / HOLD / wave dispatch, Defend, ChronoTrap anchor
  picker + shoot loop. HouseClass::AI_Attack vanilla tank loop already
  calls the predicate (now widened) - no HOUSE.CPP change needed.
- Designation read-back telemetry (10 s per craft) extended with
  drv= / 	et= / ht= / rch= (IsDriving / IsTethered / Height /
  ArchiveTarget == this LST) for the next test.

### Verified
Encoding: LLMStrategist.cpp UTF-8 no BOM, 8037 CRLF, 0 bare LF, 2055
Cyrillic. Build Release|Win32 OK, DLL+PDB deployed 30.12 09:35, MD5
E065A5B09C6BE7224137D9110FEA84B4. Committed on lmstudio (not pushed).

### Next test must show
- Under TANYA_DROP / AIR_STRIKE non-rush directives: LSTs fill to 5/5,
  no tank frozen at mission=10 queue=7; designation read-back shows
  drv=0 on the next tick then mission=7; waves commit and unload.
- HarvGuard / TankRush / Defend under a non-amphib directive still work
  on land maps (predicate is OFF there: !BasesWaterSeparated).
---

## Round 12 (30.12.2026) - designation ownership table + UNLOAD-jam re-destine

### Test evidence (11:11-11:17 session, round-11 DLL)

Two distinct failures, both root-caused from aiboost-transport.log:

**Failure 1 - reload stall on 4 LSTs (picker fixation).** LSTs id=2/3/4/11 all
designated the SAME tank id=145: 74 designate lines in ~3 min; at 11:17:36
three LSTs overwrote its NavCom with different approach cells in the same
second. The picker always takes cands[0] (nearest), and clustered LSTs share
the nearest tank. Tank 145 sat stationary (mission=10 queue=2 nav=1 drv=0
tet=0 ht=0 in 61 of 74 lines) and its queued MOVE never promoted for 3 min
(MissionClass::Assign_Mission is a single-slot queue, MISSION.CPP:385-387 -
GUARD_AREA re-parks between designation and Commence overwrote it); the
staged scan (requires Mission==MOVE) cleared stagedT[w] -> re-pick the same
tank forever. The round-10/11 state checks (queue/NavCom/radio) go false
exactly in the NavCom-thrashed window - when protection is needed most.

**Failure 2 - beach unload jam.** LST id=5 arrived with cargo=5 and NEVER
unloaded: UNLOAD-state dumps showed freeCell=0 - Desired_Load_Dir finds no
free adjacent land cell (beachhead clogged with wave-1 landed tanks). The
engine parks Mission_Unload on INITIAL_CHECK; only the 90 s force-rescue
would save it, and the wave sat frozen until then.

### Fix A - per-slot designation ownership (LLMStrategist.cpp)

- StratAmphibOpState gains desTank[w] / desId[w] / desMs[w] / desWho[w]:
  the tank THIS slot designated, its object id (pointer-reuse guard - the
  engine recycles through limbo), the FIRST-designation timestamp and the
  craft target. desMs is stamped ONCE per tank (re-designation of the same
  tank keeps the original stamp).
- Picker (StratAmphibLoadLST candidate loop): skips tanks a DIFFERENT slot
  holds a fresh record on (StratAmphibDesOwnedElsewhere) - clustered LSTs
  can no longer pile onto cands[0]; skips its OWN pinned zombie (fresh
  record older than STRAT_AMPH_DES_PIN_MS = 60 s) as a FAR candidate
  (dist > 2) - one tank that never becomes a walker cannot pin the craft
  forever; arrived walkers (dist <= 2) stay pickable for the ENTER
  handshake.
- Records written at all three designation sites: committed-pax re-stage,
  far-candidate MOVE staging, adjacent ENTER.
- LLMStrategist_IsAmphibBoarder returns true for a fresh matching record
  (scans g_AmphibOp[h->ID]) even when every transient state went false -
  vanilla AI_Attack Scatter / guard shuffles and the strategist sweeps keep
  away from owned tanks through the whole NavCom-thrashed window.
- Per-tick sweep (StratOrderAmphibOp, after wave collection): drops records
  whose tank died / was recycled (id mismatch), whose craft is gone
  (Target_Legal) or that expired (STRAT_AMPH_DES_TTL_MS = 120 s).
- Table cleared in StratAmphibResetWaveState, the commit block and the
  discharge release reset - a wave that ends never leaves owned tanks.

### Fix B - UNLOAD-jam re-destine (committed phase, at-shore branch)

- Per-slot unloadJamMs[w] window: craft at its landing cell, cargo > 0,
  stationary, Desired_Load_Dir(NULL) == 0 for 20 s -> pick via
  StratCollectReachableShoreCells(landing, 10) the first cell that (a) is
  not the jammed cell, (b) is not another slot's fresh discharge cell,
  (c) passes StratAmphibLandingCellOnFarSide, (d) has a standable AND
  unoccupied (Cell_Techno() == NULL) neighbour; set landT[w]/landWho[w],
  sailTgt[w] = TARGET_NONE, Assign_Destination + Assign_Mission(MOVE) -
  arrival re-issues UNLOAD from the fresh cell. Nothing in range -> window
  restarts. Any free cell / driving craft resets it. The 90 s force-rescue
  stays as the last resort.

### Verified

Encoding intact (LLMStrategist.cpp: UTF-8 no BOM, 8252 CRLF, 0 bare LF,
roundtrip identical). Build Release|Win32 OK (MSBuild -p: form - the rsp
file breaks /p: syntax), DLL+PDB deployed 30.12 12:42 to AIBoost2\Data.
Committed 986b90b1 on lmstudio (not pushed).

### Next test must show

1. All 7 LSTs refilling: designation lines name DIFFERENT tank ids per LST
   (no 4-craft fixation on one id); no repeated designate of the same tank
   beyond the 60 s pin.
2. Full 5/5 unloads: no «UNLOAD stuck ... no suitable adjacent cell»
   without a «re-destined to fresh shore cell» line within ~25 s; cargo
   reaches 0 on every craft.
3. Wave cycles home and reloads repeatedly (release -> gather -> commit).
4. Residual known issue (not exercised at 11:11): 8th-LST placement failure
   («production failed 2 times in a row - banned for 90000 ms»).
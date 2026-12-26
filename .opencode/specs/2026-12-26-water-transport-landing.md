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
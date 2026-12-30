# SPEC: Бот строит ПВО и ракетчиков при авиации ЛЮБОГО дома

- **Status:** IMPLEMENTED (30.12.2026, rev.3.2) — код написан, DLL собрана (Release|Win32) и задеплоена в папку мода; эмпирическая проверка в игре — следующий шаг. rev.3 уронила игру при загрузке сейва (изменён sizeof(HouseClass)) — исправлено в rev.3.1 (§9). rev.3.1: краш ушёл, но SAM так и не строился — тай-брейк HIGH выбирает не ПВО; исправлено в rev.3.2 (§10).
- **Rev.2 (30.12.2026):** тест «helipad за альянс» НЕ сработал по ожидаемой причине — `AScan` видят только ЖИВЫЕ самолёты, здание helipad его не ставит (см. §7). По решению пользователя триггер расширен: чужой **helipad / Airfield** (`BScan & (STRUCTF_HELIPAD|STRUCTF_AIRSTRIP)`) тоже включает `airthreat` как РАННЮЮ угрозу.
- **Date:** 2026-12-30
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель (требование пользователя)

Как только у кого-то (ЛЮБОГО дома, не только designated `Enemy`) появляется
авиация, бот должен:

1. строить зенитовые сооружения — STRUCT_SAM (Sam site) и STRUCT_AAGUN (AA gun);
2. строить пехоту-ракетчиков — INFANTRY_E3 (rocket soldier).

## 2. Диагностика (что было)

- Триггер ПВО в `AI_Building` (HOUSE.CPP) смотрел ТОЛЬКО на дом `Enemy`:
  `if (enemy != NULL && enemy->AScan != 0) { airthreat = true; ... }`.
  В FFA / мульти-враг картах, где «настоящий» враг без самолётов, бот не
  реагировал на авиацию других домов.
- Блок ПВО был дополнительно заперт гейтом `AI_BuildOrderBlocked`
  (rigid build order: AA ждёт фазу DONE) и могл не строиться вообще, если
  `AIAirdefenseLimit` обваливался в 0 (некоторые стратегические режимы) —
  тогда `BQuantity < prio` никогда не истинно.
- Ракетчики (INFANTRY_E3) в гарнизонном режиме держались на уровне «max 4,
  вес 1» — реакции на авиационную угрозу не было; além того, экономический
  гейт пехоты (фаза 0c, SPEC 2026-12-23) мог полностью глушить казарму.

## 3. Реализация (HOUSE.CPP)

### 3.1 Глобальный скан авиации (AI_Building, ~строка 7279)

Замена проверки `Enemy->AScan` на цикл по ВСЕМ домам:

```cpp
for (HousesType h = HOUSE_FIRST; h < HOUSE_COUNT; h++) {
    HouseClass const * hptr = HouseClass::As_Pointer(h);
    if (hptr == NULL || h == ID) continue;
    if (hptr->AScan != 0) { airthreat = true; anyair += hptr->CurAircraft; }
}
airthreat_quantity = anyair;
```

- Считаются ВСЕ остальные дома (буквально по требованию «любого дома»;
  свой дом исключён — ПВО против собственной авиации бессмысленно).
- `AScan` — битовая маска типов самолётов, перестраивается скан-проходом из
  ЖИВЫХ объектов aircraft (AIRCRAFT.CPP Unlimbo + HOUSE.CPP Scan), т.е.
  обнаружение так же свежее, как ванильное.
- Сумма `CurAircraft` всех домов с авиацией пишется в `airthreat_quantity`
  (абсолютное значение, не накопительное — иначе росло бы каждый тик).
- При первой фиксации угрозы (rising edge `airthreat`) пишется строка в
  `aiboost-action.log`: `AIR THREAT from any house (total aircraft=N)`.

### 3.2 ПВО-блок (AI_Building, ~строка 7988)

- Минимум 1: `if (airthreat && prio < 1) prio = 1;` — при активной угрозе
  всегда строится минимум одна зенитка, даже если `AIAirdefenseLimit = 0`.
- Обход rigid build order: гейты `!AI_BuildOrderBlocked(STRUCT_SAM)` и
  `!AI_BuildOrderBlocked(STRUCT_AAGUN)` заменены на
  `(airthreat || !AI_BuildOrderBlocked(...))` — при авиационной угрозе ПВО
  строится немедленно, не дожидаясь фазы DONE.

### 3.3 Ракетчики (AI_Infantry, ~строка 9587)

- Гарнизонный режим: капы E3 подняты с 4 до 8 при `airthreat`, вес с 1 до 4
  (ракетчики становятся основным ответом казармы на planes).
- Негарнизонный режим (rush/campaign): вес E3 3 → 5 при `airthreat`.
- Экономический гейт пехоты (условие `money > InfantryReserve || ...`)
  расширен для E3: `|| (airthreat && index == INFANTRY_E3)` — ракетчики
  производятся при угрозе даже без свободных денег (обе ветки
  `FIXIT_CSII`). Остальная пехота экономический гейт сохранила (решение
  SPEC 2026-12-23 фаза 0c не нарушается).

## 4. Решения

1. Триггер — `AScan != 0` ЛЮБОГО другого дома (включая союзников):
   пользователь просил буквально «любого дома». В сквармисе союзников
   практически нет; в командных картах возможны ПВО против самолётов
   союзника — принято как цена буквального требования.
2. `airthreat` остаётся sticky (никогда не сбрасывается) — как в ванили:
   одно появление авиации включает ответ навсегда до конца партии.
3. Ракетчики = INFANTRY_E3 (комментарий "rocket soldier" в HOUSE.CPP,
   "Rocket launcher" в DEFINES.H enum).
4. Экономический гейт пехоты НЕ тронут для остальных типов — только обход
   для E3 при угрозе.

## 5. Сборка и деплой

### rev.1 (30.12.2026 01:40)

- `MSBuild REDALERT\RedAlert.vcxproj /p:Configuration=Release /p:Platform=Win32`
  — success, без ошибок компиляции.
- DLL+PDB скопированы в
  `C:\Users\msi_b150i\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\`;
  размер 1553920 байт и время 30.12.2026 01:40 совпадают с исходной сборкой.

## 6. Проверка в игре (следующий шаг)

1. Сквармиш с ИИ; дождаться появления самолётов у ЛЮБОГО дома (в т.ч. не
   `Enemy`).
2. В `aiboost-action.log` искать:
   - `AIR THREAT from any house (total aircraft=N)`;
   - `BUILDING=... STRUCT_SAM` / `STRUCT_AAGUN` после этой строки;
   - `Production_Begun: INFANTRY=E3` у домов с угрозой.

## 7. Раунд-2: диагностика «helipad не сработал» + расширение триггера (30.12.2026)

### 7.1 Что показал тест T51056 (30.12 09:20–09:24)

- Тест пользователя: helipad поставлен за альянс → ноль реакции бота.
- Скан (`AIR THREAT` rising-edge) исполнялся десятки раз (`build_structure=-1`,
  `building_in_prod=0` в трейсах) и ни разу не сработал — значит у всех
  чужих домов `AScan == 0` весь=session: **helipad (здание) не ставит бит
  `AScan`**, его выставляют только живые объекты aircraft
  (`AircraftClass::Unlimbo`, AIRCRAFT.CPP:307; пересборка в
  `Recalc_Attributes`, HOUSE.CPP:10489). Поведение rev.1 корректно по своей
  спецификации — триггер «реальные самолёты».
- Самолёты 2→8 на карте принадлежали не альянсу (house 12 ничего не строил,
  `Production_Begun` только у house 13 = бот).
- Тестовые флаги сессии `AITESTFLAGS.INI`
  (`DisableAlliedHelicopters=1 DisableSovietPlanes=1 DisableTanyaDrop=1`)
  в принципе запрещали альянсу производить авиацию.
- Ванильная проверка helipad (HOUSE.CPP:7127) — только «не продавать SAM Sites»
  для `IsHuman`-домов; ПВО она не строит.

### 7.2 Решение rev.2 (выбор пользователя)

Триггер расширен: чужой **helipad или Airfield** = ранняя авиационная угроза
(владелец МОЖЕТ заспавнить авиацию в любой момент). Ответ: минимум 1 ПВО
(SAM/AAGUN, prio≥1) + ракетчики — ещё до появления первого самолёта.
Реальные самолёты по-прежнему масштабируют ответ через `airthreat_quantity`.

Реализация (тот же скан, HOUSE.CPP ~7297):

```cpp
if (hptr->BScan & (STRUCTF_HELIPAD | STRUCTF_AIRSTRIP)) { airthreat = true; anypad++; }
```

- `STRUCT_HELIPAD=14`, `STRUCT_AIRSTRIP=16` — оба `< 32`, поэтому биты есть
  в `BScan` (пишется в `Recalc_Attributes`, HOUSE.CPP:10501, пересобирается
  каждый тик — freshest как `AScan`).
- `airthreat` остаётся sticky; log-string обновлена:
  `AIR THREAT from any house (aircraft=%d, pads=%d)`.
- Свой дом по-прежнему исключён (свои helipad'ы угрозой не считаются).
- Цена решения принята пользователем: если авиация так и не построена —
  бот всё равно потратит funds на 1 ПВО + ракетчиков.

### 7.3 Сборка и деплой rev.2

- `MSBuild Release|Win32` — success (10:36).
- DLL+PDB задеплоены в папку мода; MD5 `DE5C6CF93E4F30E74D2A3A7A48FAADA2`
  совпадает у build-output и мода; строка `pads=%d` в DLL присутствует.

### 7.4 Ревизия проверки в игре

1. Помнить про `AITESTFLAGS.INI`: для теста авиации/альянса флаги
   `DisableAlliedHelicopters` / `DisableSovietPlanes` должны быть 0.
2. Теперь достаточно helipad'а (или Airfield) ЛЮБОГО чужого дома: в
   `aiboost-action.log` должна появиться строка
   `AIR THREAT from any house (aircraft=N, pads=M)` и затем
   `STRUCT_SAM` / `STRUCT_AAGUN` / `Production_Begun: INFANTRY=E3`.
3. Если и с helipad'ом строки нет — проверять, кому реально принадлежит
   helipad (нейтралы/`As_Pointer==NULL` не считаются) и не дом ли это бота.

## 8. Раунд-3: тест 11:11 — ПВО ПОСТРОИЛО, но лог молчал (30.12.2026)

### 8.1 Что показала сессия T65324 (30.12 11:11–11:17)

- Пользователь: «longbow построил, а пво не ставит».
- Фактически бот **отреагировал**: 4× `AI_Building DECISION: house=13,
  building=15 (SAM), urgency=HIGH` + 4× `Production_Begun: BUILDING=SAM,
  house=13` в 11:14:41–11:15:55 — сразу после того, как глобальный счётчик
  Aircraft пошёл вверх (7→8→9→10→12 за 11:14–11:17).
- Строка `AIR THREAT` при этом не появилась НИ РАЗУ — это баг телеметрии, а
  не функции.

### 8.2 Корневая причина молчания лога

Ванильный `AI_CalcDynamics` (HOUSE.CPP:12751-12754) ставит ТОТ ЖЕ член
`airthreat`: `if (!airthreat) { if (!Is_Ally(h) && hptr->AScan != 0)
airthreat = true; }` — и вызывается ДО нашего скана (AI_Building:7227-7230,
10% тиков + на старте матча). Rising-edge условие `airthreat &&
!prev_airthreat` в скане поэтому никогда не срабатывало: `prev` уже был true.
Функция работала, лог врал.

### 8.3 Открытые вопросы (нет телеметрии)

- Завершились ли 4 SAM (построены ли на карте)? `BQuantity[SAM]` не логировался;
  4 повторных DECISION за 75 с совместимы и с «SAM ещё не достроились»
  (prio=1, BQuantity[SAM]=0 всё ещё), и с «prio рос».
- Чьи самолёты 3→12? Дом 12 ничего не строит (Production_Begun нет,
  cur_units=40 константа); у бота (дом 13) longbow=0 mig=0 hind=0 (AirStrike
  трес). Production_Begun не логирует постройку авиации (только Factory-путь,
  BUILDING.CPP:6524). Нужен снапшот владельow.

### 8.4 rev.3 — исправления

1. **One-shot объявление** (`HOUSE.H`: новый член `airthreat_announced`):
   срабатывает при первом `airthreat == true`, НЕЗАВИСИМО от того, кто выставил
   флаг раньше (ваниль или скан). Печатает `AIR THREAT ACTIVE (one-shot):
   aircraft=N pads=M qty=Q` + разбивку по ВСЕМ домам:
   `house=%d%s AScan=%08lX pad=%d CurAircraft=%d ally=%d` (SELF помечен;
   `ally=` отвечает на вопрос, считается ли авиация самого бота угрозой
   через `Is_Ally(self)` в ванильной проверке 12752).
2. **Снапшот `AI_AirScan snapshot`** каждые 15 с, когда у ЛЮБОГО дома (включая
   SELF — он печатается всегда как базовая строка) есть AScan/pad: чей самолёт
   и чей pad на карте — прямой ответ на «чьи 12 самолётов».
3. **Состояние ПВО `AI_AirDefense state`** каждые 15 с при активном триггере:
   `SAM=%d AAGUN=%d prio=%d limit=%d qty=%d money=%d canSAM=%d canAAGUN=%d` —
   видно, достраиваются ли SAM (BQuantity растёт) и что гейтит очередь
   (prio vs BQuantity, деньги, Can_Build).
4. Неиспользуемая `prev_airthreat` удалена.

### 8.5 Сборка и деплой rev.3

- `MSBuild Release|Win32` — success (13:46), без ошибок.
- DLL+PDB задеплоены; MD5 `ADC975E0DE8908912082ECD21688ED02`, 1566720 байт,
  совпадает у build-output и папки мода; строки `AIR THREAT ACTIVE (one-shot)`,
  `AI_AirScan snapshot:`, `AI_AirDefense state:` присутствуют в DLL.

### 8.6 Проверка rev.3 в игре

1. Дать альянсу (дом 12) helipad + реальный Longbow (или заспавнить самолёт
   любому чужому дому). `AITESTFLAGS.INI`: `DisableAlliedHelicopters=0`,
   `DisableSovietPlanes=0`, если нужен тест авиации через постройку.
2. В `aiboost-action.log` ждать:
   - `AIR THREAT ACTIVE (one-shot)` + разбивка по домам (кто виновник);
   - `AI_AirScan snapshot` каждые 15 с (чей самолёт/pad, вкл. SELF-строку —
     ответы на «чьи 12 самолётов» и «считается ли своя авиация угрозой»);
   - `AI_AirDefense state` каждые 15 с (SAM/AAGUN count, prio, money,
     Can_Build — достраиваются ли SAM);
   - `Production_Begun: BUILDING=SAM` и рост `SAM=` в строках состояния.
3. Если `SAM=` в состоянии не растёт после Production_Begun — отдельный баг
   достройки/размещения (как LST-jam раунда 12), копать тогда placement.

## 9. Раунд-3.1: краш 13:49 — layout HouseClass vs сейв (30.12.2026)

### 9.1 Краш

- Жалоба пользователя «краш». `aiboost-crash.log`: 13:49:18.142, PID 75332 /
  T63748, `0xC0000005` WRITE в `0x3B5DE348` (мусор), EIP = REDALERT.DLL+0x104B30.
  Падение через 0.7 с после CNC_Init — ДО первого AI-тика (нет `AI_Building
  FIRST RUN`), т.е. новый код rev.3 в этот момент ещё не исполнялся.
- Символизация по PDB (одноразовый dbghelp-тул `symtool` в temp):
  memcpy.asm:319 ← LZOSTRAW.CPP:152 (`LZOStraw::Get`, memmove в мусор) ←
  HEAP.CPP:612 (`TFixedIHeapClass<T>::Load`, `file.Get(ptr, sizeof(T))`) ←
  SAVELOAD.CPP:700 (`TeamTypes.Load`) ← DLLInterface.cpp:2066 (`Load_Game`
  внутри `CNC_Save_Load(false, ...)`).

### 9.2 Корневая причина — rev.3 изменил sizeof(HouseClass)

- Сессия = **загрузка сейва игры** (LogFile_0:
  `GLYPHX_CNC_SAVE_GAME_PREVIEW_12-30-2026-09-24-43-206.tga`; BattleLoadDialog
  + UGC-карта; InstanceLog: «Added loaded player ...»). Тестовый流程 пользователя:
  сейв с пресет-базой (368 units / 73 buildings) грузится каждый матч.
- Сейв записан **старой DLL** (до 13:46 — rev.1/rev.2/round-12: в HouseClass НЕТ
  `airthreat_announced`). rev.3 добавил член → `sizeof(HouseClass)` +4 байта.
- Формат сейва копирует объекты **сырыми байтами** (`file.Get(ptr, sizeof(T))`),
  размеров классов в файле НЕТ. `Houses.Load` (SAVELOAD.CPP:699) читает поток
  новым размером → рассинхрон на N*4 байт → `TeamTypes.Load` получает мусор в
  `idx` → `(*this)[idx]` = мусорный указатель → memmove → AV.
- Защиты не сработали: SHA-digest ПРОШЁЛ (файл цел — рассинхрон layout, а не
  порча), `SAVEGAME_VERSION` не поднимался → version-check пропустил.
  `idx` в `TFixedIHeapClass::Load` не валидировался (ваниль) — в Release
  `(*this)[idx]` вычисляет произвольный указатель.

### 9.3 Фикс (rev.3.1)

1. **HOUSE.H**: член `airthreat_announced` УДАЛЁН — layout побайтово равен
   сборкам до rev.3 (старые сейвы снова грузятся). Оставлен комментарий-запрет:
   не добавлять data-成员 в сериализуемые классы.
2. **HOUSE.CPP**: one-shot флаг → function-local
   `static bool g_airthreat_announced[HOUSE_COUNT]` (нулевое влияние на layout).
   Вся телеметрия rev.3 сохранена (one-shot AIR THREAT, AI_AirScan snapshot,
   AI_AirDefense state).
3. **HEAP.CPP**: в `TFixedIHeapClass<T>::Load` добавлена валидация
   `if (idx < 0 || idx >= TotalCount) return(false);` — чистый отказ загрузки
   вместо AV (страховка на будущее при любых layout-изменениях).

### 9.4 Сборка и деплой rev.3.1

- `MSBuild Release|Win32` — success (14:10), без ошибок.
- DLL+PDB задеплоены (игра не была запущена); MD5
  `D40278C678560A7927F2F92EFADCA603`; строки `AIR THREAT ACTIVE (one-shot)`,
  `AI_AirScan snapshot:`, `AI_AirDefense state:` присутствуют в DLL.

### 9.5 Проверка

1. Загрузить тот же сейв (от 30.12 09:24/12:24) — должен загрузиться без краша.
2. Затем — чеклист §8.6 (one-shot AIR THREAT + разбивка по домам, snapshot,
   AI_AirDefense state, рост SAM=).
3. **Правило на будущее:** никогда не менять размер сериализуемых классов
   (HouseClass / UnitClass / BuildingClass / ... — всё, что попадает в сейв
   через `TFixedIHeapClass::Load`). Новые поля — только function-local static
   или в несериализуемых структурах; либо поднимать SAVEGAME_VERSION осознанно.

## 10. Раунд-3.2: сейв грузится, но SAM не строится — тай-брейк HIGH (30.12.2026)

### 10.1 Тест 14:32 (сессия T74412, 14:32:36–14:37:37)

- Краш ушёл: rev.3.1 загрузила сейв, сессия прожила 5 минут.
- Вся телеметрия rev.3.1 заработала:
  - `AIR THREAT ACTIVE (one-shot): aircraft=1 pads=1 qty=1 house=13` (14:32:48);
  - снапшоты: house=12 (враг-альянс) `AScan=00000020 pad=1 CurAircraft=1`,
    SELF (13) `pad=1` + свои самолёты (CurAircraft до 6);
  - `AI_AirDefense state`: `SAM=0 AAGUN=0 prio=15 limit=15 qty=1 money=2474..40588
    canSAM=1 canAAGUN=0` — все gating-значения ЗЕЛЁНЫЕ, SAM=0 все 5 минут.
- Решения: `AI_Building DECISION building=31 (TESLA)` ×4 и `building=18 (APWR)`
  ×4 — вместо SAM. E3 (ракетчики) наконец начались только в конце (14:37:32, ×2).

### 10.2 Корневая причина — SAM проигрывает тай-брейк HIGH

- Выбор SAM реально клался в очередь: блок ПВО (HOUSE.CPP ~8098) при
  `airthreat=true, BQuantity[SAM]=0 < prio=15, Can_Build=1, money>cost`
  аллоцирует `BuildChoiceClass(URGENCY_HIGH, STRUCT_SAM)`.
- Но выбор итогового здания: дефолтный скан (8494) берёт ПЕРВЫЙ вариант
  с максимальной срочностью (строгое `>`). Энергоблок (7419:
  `powerUrgency = Power<Drain ? CRITICAL : HIGH`) и Tesla-coil (7916-7932:
  `BQuantity[TESLA] < prio ? HIGH : MEDIUM`) аллоцируются РАНЬШЕ SAM (8098)
  и выигрывают дефолт.
- Ни одно из 6 правило тай-брейков HIGH (helipad-parity, dock, chain-silo,
  LLM-prefers, airPad-parity, war-factory) ПВО не приоритизирует:
  `LLMStrategist_PrefersStructure(SAM)` = true только при DEFEND, а LLM-директивы
  сессии были TANYA_DROP / AIR_STRIKE. Итог: 5 минут TSLA/APWR под самолётами.

### 10.3 Фикс rev.3.2 — AA-first в HIGH-ветке

- В начало ветки `best == URGENCY_HIGH` (после `bool llmPick = false;`)
  добавлено правило: при `airthreat` выбрать первый не-banned вариант
  `STRUCT_SAM`/`STRUCT_AAGUN` с urgency==best, выставить `llmPick=true` —
  остальные правила (они под `!llmPick`) уступают.
- Правило helipad-parity теперь тоже под `!llmPick` (не перехватывает tick у ПВО).
- Голодание исключено: варианты SAM/AAGUN клалятся только пока
  `BQuantity < prio` (блок ПВО), т.е. очередь сама ограничена лимитом ПВО.
- Layout HouseClass НЕ менялся (lesson §9.3) — старые сейвы грузятся.

### 10.4 Сборка и деплой rev.3.2

- `MSBuild Release|Win32` — success (14:44), без ошибок.
- DLL+PDB задеплоены; MD5 `9104B85DE000562E15665851039B05B8`.

### 10.5 Проверка (следующий тест)

1. После `AIR THREAT ACTIVE (one-shot)` в течение нескольких тиков
   `AI_Building DECISION: building=15` (SAM) и `Production_Begun: BUILDING=SAM`.
2. `AI_AirDefense state`: `SAM=` растёт; после достижения prio решения
   возвращаются к TSLA/APWR/заводу (голодания нет).
3. E3-ракетчики: `Production_Begun: INFANTRY=E3` параллельно (блок ~9698
   уже привязан к airthreat).
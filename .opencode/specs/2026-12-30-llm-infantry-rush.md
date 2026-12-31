# SPEC: LLM-решение об пехотном раше в начале боя + жёсткие тестовые флаги

- **Status:** IMPLEMENTED (30.12.2026) — код написан, DLL собрана (Release|Win32,
  MD5 31C9B79FE7893A2B15CB31FAE20558A4) и задеплоена в папку мода вместе с
  обновлёнными AIBOOST.INI / AITESTFLAGS.INI; эмпирическая проверка в игре —
  следующий шаг (T10)
- **Date:** 2026-12-30
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель

Когда базы играющих/ИИ-сторон **близко друг к другу** в начале боя, ИИ должен
**спросить LLM**, стоит ли открывать бой **пехотным рашем** (бараки → масса
пехоты → давление на базу врага) вместо нормальной экономики/танковой
последовательности. Решение принимает LLM (один запрос на дом за матч), а не
захардкошенная логика расстояния: расстояние — только триггер запроса.

Дополнительно — **жёсткие тестовые флаги** в `AITESTFLAGS.INI`:
принудительно включить (`ForceInfantryRush`) или жёстко выключить
(`DisableInfantryRush`) стратегию, минуя LLM-опрос.

---

## 2. Дизайн

### 2.1.Doctrina: существующий режим 5 (INFANTRY_RUSH)

Раш переиспользует уже существующую и отлаженную доктрину
`AIPersonalStrategyMode == 5` ("Infantry rush, just barracks/tents"):

- `AI_Building` (HOUSE.CPP ~7487/7504): приоритет бараков = `AIBarracksLimit`
  при наличии НПЗ;
- `AI_Build_Order_Phase` / `AI_BuildOrderBlocked` (~11739/11848): режим 5
  обходит фазовые гейты build order;
- `AI_CalcDynamics` (~13235): лимиты режима 5 — 5 бараков, 0 варфэктори,
  0 флот/воздух/ПВО, `AIMaxInfantryNr = 200`, неограниченные траты на пехоту
  (`InfantryReserve = 100`, `InfantryBaseMult = 5000`).

Боевое поведение пехоты — ванильная логика команд (как у случайного режима 5).
Отдельная система «пехотной волны-атаки» НЕ добавляется (отмечено как
возможное будущее расширение).

### 2.2. Состояние: HouseClass layout заморожен

Коммит fbe62084: saves raw-copy HouseClass — **новые data-менберы запрещены**.
Всё новое per-house состояние — module-level массивы в `LLMStrategy.cpp`
(по образцу `g_decisions[]`), в `HOUSE.H` добавляется только объявление
метода (sizeof не меняется).

### 2.3. Поток решения (HOUSE.CPP)

`HouseClass::AI()` (~1040): новый вызов `AI_UpdateLLMRushAnalysis()` для
всех неигровых домов — **вне** гейта `Rule.AIUseLLM` (тестовые флаги должны
работать и без LLM).

`HouseClass::AI_UpdateLLMRushAnalysis()` (рядом с `AI_UpdateLLMNavyAnalysis`):

1. `LLMStrategy_RushProcessed(ID)` → выход (решение дома уже закрыто).
2. Троттлер 5 с: `LLMStrategy_RushThrottleOK(ID, GetTickCount())`.
3. **Тестовые флаги** (приоритет над всем):
   - `Rule.AITestForceInfantryRush` → применить доктрину принудительно
     (force=true, обход пина `AIStrategyMode` и конфликта с режимом 3),
     `MarkRushProcessed`, выход. Если вместе стоит Disable — force побеждает
     (логируется).
   - `Rule.AITestDisableInfantryRush` → лог «жёстко выключено»,
     `MarkRushProcessed`, выход.
4. **LLM-путь** (контракт как у useNavy): требуются `Rule.AIUseLLM` и
   `Rule.AILLMApplyStrategy` и `Rule.AIStrategyMode == 0`; иначе
   `MarkRushProcessed` + лог (одна строка, без ретраев).
5. Дистанция: враг = `LLMStrategist_FindMainEnemy(this)` (ближайший не-аллай с
   ConYard, приоритет по presence); базы = `LLMStrategist_FindBaseCell`
   (ConYard, иначе центроид построек). Враг/базы ещё не найдены → выход без
   пометки (ретрай в следующем 5-сек окне).
   `dist = Chebyshev(myBase, enemyBase)` в клетках.
6. `dist > Rule.AILLMInfantryRushMaxBaseDist` → лог «базы далеко — запрос не
   отправляется», `MarkRushProcessed`, выход. (Расстояние — триггер, а не
   решение; решение всегда за LLM.)
7. `LLMStrategy_GetRushDecision(ID) != LLM_RUSH_UNKNOWN` → применить:
   - `LLM_RUSH_YES` → `AI_ApplyInfantryRushDoctrine(this, force=false,
     "LLM infantryRush=infantry_rush")`;
   - `LLM_RUSH_NO` → лог «normal build»;
   затем `MarkRushProcessed`.
8. Иначе → `LLMStrategy_RequestRushAnalysis(ID, faction_is_soviet, dist)`.
   Отказ (busy/cooldown/render) → ретрай в следующем окне (в отличие от
   navy-пути здесь нет вечного «asked»: in-flight гейт — флаг `g_rush_busy`
   внутри модуля; ошибка воркера ставит cooldown 15 с и дом ретраит).

`AI_ApplyInfantryRushDoctrine(house, force, source)` (file-static в HOUSE.CPP):

- force=false и `Rule.AIStrategyMode != 0` → skip (пин из INI, лог);
- force=false и `AIPersonalStrategyMode == 3` → skip (naval rush держится, лог);
- `AIPersonalStrategyMode = 5`;
- `LLMStrategy_MarkRushApplied(ID)` — латч «доктрина применена» (см. 2.5);
- лог (`AI_MOD_LLM` + `LLMStrategy_Log`): дом, source, прежнее значение;
- немедленный `AI_CalcDynamics()` — лимиты режима 5 применяются сразу (как
  immediate-pass у naval-решения, HOUSE.CPP ~12739).

### 2.4. LLM-запрос (LLMStrategy.cpp / LLMStrategy.h)

Одиноразовый анализ по образцу useNavy, **отдельный** busy/cooldown/decision:

```cpp
#define LLM_RUSH_UNKNOWN (-1)
#define LLM_RUSH_NO       0
#define LLM_RUSH_YES      1

bool LLMStrategy_RequestRushAnalysis(int house_id, int faction_is_soviet, int base_dist_cells);
int  LLMStrategy_GetRushDecision(int house_id);
bool LLMStrategy_RushApplied(int house_id);
void LLMStrategy_MarkRushApplied(int house_id);
bool LLMStrategy_RushProcessed(int house_id);
void LLMStrategy_MarkRushProcessed(int house_id);
bool LLMStrategy_RushThrottleOK(int house_id, unsigned long now_ms);
```

- Состояние: `g_rush_busy`, `g_rush_cooldown_until`, `g_rush_decisions[]`,
  `g_rush_applied[]`, `g_rush_processed[]`, `g_rush_attempt_ms[]`.
  `LLMStrategy_Reset()` (вызывается из `HouseClass::Init`, HOUSE.CPP ~981)
  сбрасывает всё, кроме `g_rush_busy` (in-flight воркер сам себя чистит;
  generation-guard отбрасывает устаревший результат — как у navy).
- `LLMStrategy_RequestRushAnalysis`: гейты (house range, `Rule.AIUseLLM`,
  cooldown, CAS `g_rush_busy`), рендер карты `LLM_Build_Map_Png` (на игровом
  потоке, как у navy), промпт, `_beginthreadex(LLM_Rush_Thread_Proc)`.
- Промпт: фракция, дистанция между ConYard (клетки, Chebyshev), размер карты,
  water%, опционально PNG карты; вопрос infantryRush; ответы — ровно токен
  `infantry_rush` или `normal`.
- Парсер `LLM_Parse_Rush_Decision` по образцу `LLM_Parse_Navy_Decision`
  (lowercase, первый токен; primary `infantry_rush`/`normal`, alt
  `infantry rush`/`no rush`).
- Воркер: HTTP POST через общий `LLM_Http_Post` (сокет на вызов — параллельно
  с navy-воркером безопасно), success+generation → запись в
  `g_rush_decisions[house]`; failure → `g_rush_cooldown_until = now+15s`;
  debug-лог как у navy (response в `aiboost-llm-rush-response.json`).

### 2.5. Латч «доктрина применена» (`g_rush_applied[]`)

Используется в трёх точках HOUSE.CPP:

1. `AI_Infantry` (~9804): garrison-override —
   `aibGarrison = !Rule.AIInfantryRush && !LLMStrategy_RushApplied(ID) &&
   Session.Type != GAME_NORMAL` — домам с рашем даются ПОЛные веса пехоты
   (иначе `Rule.AIInfantryRush=false` держал бы их в гарнизонном режиме, и
   режим 5 производил бы только 5 riflemen + 4 rocket soldiers).
2. `AI_StrategySwitcher` (~13573): не переслучайывать режим 5/6 при
   `AIDetectedNavalWar`, если дом залочен (`!LLMStrategy_RushApplied(ID)`).
3. (косвенно) force-путь 2.3.

### 2.6. Тестовые флаги (RULES.H / RULES.CPP / AITESTFLAGS.INI)

- `RULES.H`: `bool AITestForceInfantryRush = false;`,
  `bool AITestDisableInfantryRush = false;` (рядом с другими AITest*),
  `int AILLMInfantryRushMaxBaseDist = 32;` (рядом с AILLM*).
- `RulesClass::LoadTestFlags`: читать оба ключа (`Get_Bool(..., false)`) в
  ветке «секция есть»; в ветке «секции нет» — явно сбросить в false;
  расширить лог загрузки.
- `RulesClass::General`: `AILLMInfantryRushMaxBaseDist =
  ini.Get_Int(MOREQOL, "AILLMInfantryRushMaxBaseDist", 32);` + добавить в
  дамп-лог LLM-конфига.
- `AITESTFLAGS.INI` (шаблон WorkshopContent\AIBoost\CCDATA): два новых ключа
  с комментариями (по умолчанию false; force побеждает disable; force требует
  только `!IsHuman`, обходит пин `AIStrategyMode`).
- `AIBOOST.INI` (шаблон): `AILLMInfantryRushMaxBaseDist=32` в блоке AILLM.

### 2.7. Обёртки LLMStrategist (переиспользование хелперов)

`LLMStrategist.h/.cpp` — два публенных тонких обёртки над file-static
хелперами (единый источник логики поиска базы/врага):

```cpp
bool LLMStrategist_FindBaseCell(HouseClass* h, int& wx, int& wy);  // StratGetHouseBaseCell
HouseClass* LLMStrategist_FindMainEnemy(HouseClass* h);            // StratFindEnemyHouse
```

---

## 3. Задачи

- [x] T1. SPEC-файл (этот).
- [x] T2. LLMStrategy.h: enum LLM_RUSH_* + объявление API.
- [x] T3. LLMStrategy.cpp: состояние, Reset, промпт, парсер, request, воркер,
      API-реализации, троттлер.
- [x] T4. LLMStrategist.h/.cpp: обёртки FindBaseCell / FindMainEnemy.
- [x] T5. RULES.H/.CPP: AILLMInfantryRushMaxBaseDist + 2 тестовых флага +
      LoadTestFlags + дамп-логи.
- [x] T6. HOUSE.H: объявление AI_UpdateLLMRushAnalysis (только метод).
- [x] T7. HOUSE.CPP: вызов в AI(), AI_UpdateLLMRushAnalysis +
      AI_ApplyInfantryRushDoctrine, garrison-override в AI_Infantry,
      правки AI_StrategySwitcher (pin-bypass для force, lock-guard для
      переслучайывания).
- [x] T8. Шаблоны AIBOOST.INI + AITESTFLAGS.INI (+ деплой копий в папку мода
      `...\AIBoost2\CCDATA\`).
- [x] T9. Сборка MSBuild Release|Win32 (0 errors) + деплой DLL/PDB
      (skill build-deploy-mod; MD5 31C9B79FE7893A2B15CB31FAE20558A4, размер и
      время совпадают в repo и папке мода).
- [ ] T10. Проверка логов (skill find-aiboost-logs): ForceInfantryRush=true →
      режим 5 применён у всех комп-домов; без флага + близкие базы → LLM-запрос
      и решение; DisableInfantryRush=true → ничего.
- [x] T11. Фикс доктрины режима 5 по итогам партии 30.12 23:38 (см. раздел 6;
      commit e0e3d656): порядок power → barracks → refinery, ≤2 барака, 1 будка
      собак после начала волны, ва-банк атака всей пехотой.
- [ ] T12. Проверка в игре после T11: в `aiboost-action.log` Production_Begun —
      POWR → BARR → PROC → (2-й BARR) → KENN (последняя поздно); пехота сразу
      идёт в атаку (не стоит гарнизонem); танковый раш (режим 6) — регресс- check:
      пехота по-прежнему страхует базу.

---

## 4. Решения

- 2026-12-30: Раш = существующая доктрина режима 5 (не новая система атаки);
  боевое поведение пехоты — ванильные команды.
- 2026-12-30: Всё per-house состояние — в LLMStrategy.cpp (HouseClass
  заморожен, fbe62084); в HOUSE.H только объявление метода.
- 2026-12-30: Расстояние — триггер LLM-запроса (дефолт 32 клетки,
  AILLMInfantryRushMaxBaseDist), решение всегда за LLM; базы далеко → запрос не
  отправляется.
- 2026-12-30: LLM-путь соблюдает контракт useNavy (`AIUseLLM` +
  `AILLMApplyStrategy` + `AIStrategyMode == 0`); force-тестовый флаг обходит
  пин `AIStrategyMode` (иначе он бесполезен с.shipped-конфигом
  AIStrategyMode=1) и конфликт с naval rush (режим 3).
- 2026-12-30: Force побеждает Disable при обоих true (логируется).
- 2026-12-30: Отдельный busy/cooldown у rush-анализа (не делить g_busy с
  navy); Winsock-сокет на вызов в LLM_Http_Post → параллельные воркеры безопасны.
- 2026-12-30: LLM-путь требует `AIStrategyMode=0` (контракт useNavy); с
  shipped-конфигом `AIStrategyMode=1` он закрывается с логом-пояснением, а
  force-тестовый флаг работает и при `=1` (обходит пин в AI_StrategySwitcher).
- 2026-12-30: Шаблоны AIBOOST.INI / AITESTFLAGS.INI задеплоены в
  `...\AIBoost2\CCDATA\` (копии папке мода до правки совпадали с шаблонами репо
  → существующие значения флагов пользователя сохранены, добавлены только
  новые ключи со значениями по умолчанию false).

---

## 5. Верификация

1. `MSBuild REDALERT.vcxproj /p:Configuration=Release /p:Platform=Win32` —
   0 errors.
2. Деплой в `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\` (skill
   build-deploy-mod).
3. Игра: `ForceInfantryRush=true` → в `aiboost-action.log` строка применения
   доктрины для комп-домов, Production_Begun — бараки первыми, варфэктори нет.
4. Игра: без флагов, `AIUseLLM=true`, базы близко → в `aiboost-llm.log`
   запрос infantryRush и токен-ответ; применение или «normal build».
5. Обратная совместимость: save/load не затронут (layout HouseClass не
   менялся — проверка diff'ом HOUSE.H).

---

## 6. Фикс доктрины режима 5 (30.12 → 31.12, commit e0e3d656)

Партия 30.12 23:38 (ForceInfantryRush=true) показала: режим 5 применился, но
доктрина вела себя не как раш — `POWR → PROC → BARR → KENN → BARR → BARR`
(обогатитель раньше барака, 3+ барака, 2 будки собак) и пехота стояла базой
(поздно, «не раш пехотой»). Пользователь: барак первым после электростанции,
потом обогатитель; второй барак можно, третий нет; собак — одна будка в
поддержку после начала волны; «максимально быстро барак, спам пехот и в атаку
сразу»; танковый раш — пехота страхует базу, пехотный раш — «ва-банк вся
пехота».

Корни в коде:

1. Режим 5 полностью обходил фазовые гейты (`AI_Build_Order_Phase` → DONE,
   `AI_BuildOrderBlocked` → false) — порядок стройки получался случайным.
2. `AIBarracksLimit = 5`, `AIDogKennelLimit = 2`, `AIRefineryLimit = 5`.
3. Ванильный таймер атаки в RA мёртв: `HouseClass::Attack` нигде не
   декрементится → `Check_Attack` (требует `Attack == 0`) никогда не срабатывает
   → `AI_Attack` не запускается; атаки идут только через LLM-директивы или
   куistik `AISpeedRush=1`.
4. `aibHoldInfantry = LLMStrategist_GroundRushActive()` держал ВЕСЬ пехоту в
   `MISSION_GUARD_AREA` при директиве TANK_RUSH (или до первой директивы) —
   пехота раша стояла базой.

Правки (HOUSE.CPP):

- `AI_Build_Order_Phase`: для режима 5 своя строгая цепочка 1=power →
  2=barracks → 3=refinery → DONE (режимы 3/4 как были DONE). Второй барак и
  будка собак (stPhase=DONE) строятся только после цепочки, т.е. после начала
  волны пехоты.
- `AI_BuildOrderBlocked`: bypass оставлен только для режимов 3/4; режим 5
  проходит фазовый гейт.
- Лимиты режима 5 (`AI_CalcDynamics`): `AIBarracksLimit` 5→2,
  `AIDogKennelLimit` 2→1, `AIRefineryLimit` 5→2.
- `HouseClass::AI()` (~1589): ва-банк-молот — каждый тик вся пехота комп-дома
  в режиме 5 получает `MISSION_HUNT` (механизм как у `AISpeedRush=1`, но только
  пехота;harvesters не трогаются; пропуск при LLM-директиве DEFEND).
- `AI_Attack`: `aibHoldInfantry` теперь исключает режим 5 (танковый раш 6
  сохраняет гарнизон-hold); `PercentageToSend = 100` + `forced` для режима 5.

### 6.1. Групповые вылазки (31.12, тот же файл)

Пользователь: «пехоту надо группами по несколько человек, если стоит дот,
чтобы они по одному не погибали, а толпой… пять создал и вперед» — одиночный
стрелок, вышедший один под турель врага, умирает поодиночке. Молот сделан
групповым и Stateless (HouseClass заморожен, fbe62084):

- «ждущие» = пехота дома с миссией != `MISSION_HUNT` (свежесозданная пехота
  получает `MISSION_GUARD` — стоит на базе; INFANTRY.CPP ~371);
- пока `waiting < 5` (`aibInfRushGroup`) — никто не трогается;
- как только набралось >= 5 — ВСЕ ждущие одновременно получают `MISSION_HUNT`
  и идут толпой; уже атакующие (HUNT) не пересчитываются и продолжают бой;
- новые подкрепления копят следующую группу («пять создал и вперед»).

### 6.2. Утечки денег в режиме 5 (31.12, партия 00:12, фикс в том же файле)

Партия 31.12 00:12 (ForceInfantryRush): строгий порядок заработал
(POWR → BARR → PROC ✓, 25 пехоты), но бот «пошёл в танки»: WEAP в 00:12:44,
3TNK в 00:13:08 (деньги=1990), FIX в 00:13:55, APWR в 00:13:43 — бюджет
раша сливался не в пехоту.

Корни:

1. LLM-стратег выдавал директиву TANK_RUSH дому в режиме 5; цикл
   «preferred structures» (~8346) ставил WEAP с ЖЁСТКОМ лимитом 2, игнорируя
   `AIWarFactoryLimit = 0` режима → варфэктори построился → танковая
   доктрина (~9134) купила 3TNK.
2. `AIRepairBayLimit = 1` в режиме 5 разрешал FIX.

Правки:

- Цикл preferred structures: лимиты дома приоритетнее жёстких — WEAP →
  `AIWarFactoryLimit`, BARRACKS/TENT → `AIBarracksLimit`, SHIP_YARD/SUB_PEN →
  `AINavalLimit`, HELIPAD → `AIHelipad*Limit` (limit=0 → пропуск).
- Режим 5: `AIRepairBayLimit` 1 → 0 (все кредиты в пехоту).
- Танковая доктрина (~9134): гей `AIPersonalStrategyMode != 5` — защита на
  случай пред-размещённого/захваченного варфэктори (без него Can_Build
  не пустит технику, и взвешенный выбор берёт только пехоту).

Собрано Release|Win32 (0 errors), задеплоено. Проверка — следующая партия:
никаких WEAP/FIX/UNIT-танков у дома в режиме 5, только пехота.

### 6.3. Составные волны (31.12, партия 00:12 → фикс)

Пользователь: «три собаки стоят, танк и ракетница никуда не поехали,
харвейстер ладно уж оставь возить ресурсы, гренадеров мало, сделай 10
пулеметчиков, 10 гренадеров и кинь в атаку с парой собак, и делай вторые
волны».

Причина «стоящих»: старый порог «5 любых пехотников» срабатывал один раз —
поздно рождённые собаки/ракеты оставались у базы навсегда; танк (утечка 6.2)
не атаковал вообще (таймер атаки мёртв, молот был только пехотный); случайный
вес typetrack давал мало гренадеров (E1=3, E2=2, E3=3/5, dogs=3, E4=2).

Правки (HOUSE.CPP):

- **Квоты производства** (AI_Infantry, блок перед typetrack, только режим 5,
  не кампания): детерминированный выбор вместо случайного веса —
  1) держать 2 собаки в ожидании (будка стоит, alive < 4);
  2) INFANTRY_E1 (пулемётчики) пока waiting < 10;
  3) INFANTRY_E2 (гренадеры) пока waiting < 10;
  waiting = Mission != MISSION_HUNT (stateless). Лог: "AI_Infantry wave quota".
- **Молот → составная волна** (HouseClass::AI()): волна выходит, когда
  waiting-квоты заполнены (E1 >= 10 или не строится; E2 >= 10 или не строится;
  будка стоит → dogs waiting >= 2 ИЛИ alive dogs >= 4 — развязка от дедлока,
  если пёс из прошлой волны ещё жив). Выходит ВСЯ ожидающая пехота сразу
  (поздние ракеты/огнеметы/собаки — никто не стоит); производство сразу
  начинает следующий цикл → вторые/третьи волны.
- **Танки в атаку**: молот теперь шлёт и все боевые Units (кроме
  UNIT_HARVESTER — «оставь возить ресурсы» — и UNIT_MCV) в MISSION_HUNT
  каждый тик.

Собрано Release|Win32 (0 errors), задеплоено. Проверка — следующая партия:
волны 10 E1 + 10 E2 + 2 собаки уходят группами, вторые волны следуют,
лог "AI_Infantry wave quota" виден, харвестеры работают.

### 6.4. Перехват вражеской пехоты (31.12, партия 00:46 → фикс)

Пользователь: «пехота тупо бежит к главному зданию и игнорирует
пулеметчиков... она должна идти на здания, но если ей мешает пехота, то
ее уничтожать, у меня 5 пулеметчиков стояли и всю пехоту бота уничтожили
пока те мимо бежали».

MISSION_HUNT выбирает цель через Greatest_Threat(THREAT_NORMAL) — вражеская
пехота в него попадает, но приоритет у зданий/машин, и солдаты пробегают
рядом с 5 стоящими пулемётчиками, пока те их косит.

Правка (HOUSE.CPP, молот): интерцепт-свип каждый тик для всех своих
MISSION_HUNT пехотников — ближайшая вражеская боевая пехота (не свои, не
союзники, не defeated) в радиусе 8 клеток становится TarCom
(Assign_Target) с приоритетом над текущей целью. Как только интерцептор
умер/ушёл дальше 8 клеток — Greatest_Threat сам вернёт волну к зданиям.
Не-интерцепторы: engineer, spy, thief, medic, general, гражданские
(INFANTRY_C1..CHAN). Кандидаты собираются из глобального списка Infantry
(EXTERNS.H) с фильтром по дому, буфер 192.

Собрано Release|Win32 (0 errors), задеплоено (1585664 байта, 31.12
11:27). Проверка — следующая партия: волна по дороге к базе врага
разбирает стоящую вражескую пехоту, не теряя состав на турелях.

### 6.5. Танковый фолбэк: волны не продавили → танки (31.12, партия 11:27 → фикс)

Пользователь: «если 2-3 волны пехоты не победили надо переходить в
танки».

Реализация (HOUSE.CPP), stateless-счётчик в модульном массиве
(aibRushWavesSent[HOUSE_COUNT] — layout HouseClass заморожен, fbe62084;
сбрасывается при рестарте/загрузке — фолбэк просто перевооружается):

- **Счётчик волн**: молот считает волну = отправка >= 10 пехотинков за
  тик (порог AIB_TANK_FALLBACK_WAVES = 3, константа). При достижении
  порога — лог "switching to tanks" + немедленный вызов AI_CalcDynamics
  (иначе пивот ждал бы редкого прохода динамики).
- **AI_CalcDynamics (блок режима 5)**: при фолбэке AIWarFactoryLimit
  0→1, AIMaxTanksNr 0→30, Rule.InfantryReserve 100→999999 и
  InfantryBaseMult 5000→0 — оба ванильных гейта пехоты (AI_Infantry
  ~10014: деньги > reserve ИЛИ infantry < buildings * mult) умирают,
  казармы замолкают, все кредиты идут в танковый поток. Остальное
  (naval/heli/оборона) остаётся locked.
- **Гейт танковой доктрины (AI_Unit ~9237)**: режим 5 открывается при
  фолбэке — Main Battle Tank детерминированно, как у всех скими-домов.
- **Квоты AI_Infantry**: останавливаются при фолбэке (иначе продолжать
  сливать деньги в казармы); молот при фолбэке releases всех ожидающих
  без квот-гейта (остатки едут с танками, а не стоят у базы вечно).
- Харвестеры/MCV не трогаются; уже идущая пехота продолжает драться
  (молот шлёт и её, и все боевые Units каждый тик).

Собрано Release|Win32 (0 errors). Деплой отложен: игра была запущена
(ClientG 88864) - DLL занята; задеплоить после закрытия игры.

### 6.6. Ракетчики: приоритет огненным башням и ДОТам (31.12, партия 11:45 → фикс)

Пользователь: «ракетчикам приоритизируй стрельбу по огненным вышкам и
дотам».

Правка (HOUSE.CPP, интерцепт-свип молота): каждый охотящийся
INFANTRY_E3 (ракетчик) сначала ищет ближайшую вражескую ОГНЕННУЮ БАШНЮ
(STRUCT_FLAME_TURRET) или ДОТ (STRUCT_PILLBOX / STRUCT_CAMOPILLBOX) в
радиусе 8 клеток и целится в неё - это приоритет над интерцептором-
пехотой (пехота ниже по коду). Кандидаты - глобальный список Buildings
с фильтром по дому (враг, не ally, не defeated), буфер 64. Camo-ДОТ,
ещё не легальная цель, пропускается (Target_Legal). Как только башня
умерла/ушла из радиуса - Greatest_Threat возвращает волну к зданиям.
Работает и в танковом фолбэке (свип общий для режима 5).

Собрано Release|Win32 (0 errors), задеплоено (1586688 байт, 31.12
11:57) - вместе с танковым фолбэком (6.5), игра к тому моменту была
закрыта.

### 6.7. Вся волна сваливает на ДОТы, а не пробегает мимо (31.12, партия 11:57 → фикс)

Пользователь: «если доты стоят слать мимо них пулеметчиков змейком
бесполезно, надо или кучу пулеметчиков на дот или ждать ракетчиков и
стоять от дота подальше или обходить».

Правка (HOUSE.CPP, интерцепт-свип): правило приоритета огненных башен/
ДОТов (6.6, было только для E3) расширено на ВСЮ охотящуюся пехоту
кроме собак (собаки melee-only - цель-здание их остановила бы). Волна
по конструкции уже большая группа (10 E1 + 10 E2 + собаки, выходят
вместе) - теперь при сближении с вражеской башней/ДОТом (<= 8 клеток)
вся волна фокусит её («куча пулемётчиков на дот»), а не протискивается
«змейкой» под огнём. Как башня умирает/уходит из радиуса -
Greatest_Threat возвращает волну к главной цели. Собаки исключены.
Варианты «ждать ракетчиков и стоять подальше» и «обходить» не
реализованы (hold конфликтует с непрерывным давлением волн; обход
требует планирования пути) - фолбэк-приоритет E3 на башни (6.6)
остаётся частью этого же правила.

Собрано Release|Win32 (0 errors), задеплоено (1586688 байт, 31.12
12:10), игра была закрыта.

### 6.8. Откат 6.7 + ракетчики в волне + сборка волны в кучу (31.12, партия 12:10 → фикс)

Пользователь: «да, но просто сжечь волну нет смысла, не останавливать
надо если она может пройти, если бегут по одному их расстреливает,
надо пачками» и «волну надо не растягивать, их надо иногда подбирать
в кучу, бегут с разной скоростью».

Три правки (HOUSE.CPP):

1. **Откат 6.7**: правило приоритета башен/ДОТов возвращено на
   «только ракетчики (E3)» - волна больше не встаёт у башни, а идёт
   дальше пачками (волна и так выпускается всей группой, поодиноких
   не остаётся); от башни отделяются только E3.
2. **Квота E3 в AI_Infantry**: если у врага стоит огненная башня /
   ДОТ / камуф-ДОТ (скан Buildings, один hit = early exit), в микс
   волны добавляется квота 4 ожидающих INFANTRY_E3 между E1 и E2 -
   ракетчики единственный structure-killer волны, а свип даёт им
   приоритет по башням. Нет башен - классическая волна 10+10+собаки
   без задержки. Лог квоты расширен (E3=%d, enemy towers=%d).
3. **Rally «собрать в кучу»** (молот, после интерцепт-свипа): каждые
   AIB_RALLY_PERIOD=20 секунд (stateless-таймер: глобальный ::Frame,
   тикает в CONQUER.CPP; окно = 1 секунда) считается центроид всех
   охотящихся пехотинков; каждый отставший дальше 6 клеток от
   центроида перенацеливается на текущую цель «якоря» (пехотинец,
   ближайший к центроиду). HUNT-юниты идут к своей цели - отставшие
   сходятся обратно в стаю вместо «змейки» поодиночке. Условие:
   >= 4 охотящихся (реальная волна на поле) и легальная цель якоря.
   Работает и в танковом фолбэке (свип общий).

Собрано Release|Win32 (0 errors), задеплоено (1587200 байт, 31.12
12:36), игра была закрыта.

### 6.9. Детерминированный выбор пехотного раша: расстояние + вероятность, без LLM (31.12, партия 14:49 → фикс)

Проблема партии 14:49 (пользователь: «почему не выбрал пехотный раш?»):
(a) `ForceInfantryRush` затёрся дефолтным `false` при Workshop-ресинхроне
мода при запуске (файл изменён в 14:49:06, за 6 с до старта; шапка самого
AITESTFLAGS.INI предупреждает об этом); (b) без флага решение отдавалось
LLM-анализу, но у домика-противника базы оказались в 34 клетках > 32
(`AILLMInfantryRushMaxBaseDist`) → запрос даже не отправлялся («no
infantry-rush query, normal build»), а живой страт-директив LLM выдал
TANK_RUSH.

Решение пользователя: «сделай без ллм по расстоянию и параметр
вероятности 50% в ini выбора этой стратегии».

Реализация:

- **RULES.H / RULES.CPP**: новый параметр `AIInfantryRushChance`
  (секция [AIBoost] AIBOOST.INI, default 50, 0 = никогда, 100 = всегда);
  добавлен в лог конфигурации (`infantry_rush_chance=%d%%`).
- **HOUSE.CPP `AI_UpdateLLMRushAnalysis`**: шаг 3 переписан - LLM больше
  НЕ участвует в решении. Порядок: (1) ForceInfantryRush - доктрина,
  close; (2) DisableInfantryRush - close; (3) `AIStrategyMode != 0`
  (пин из INI) - close, режим и так задан AI_StrategySwitcher;
  (4) Чебышёв-дистанция баз (тихий ретрай, пока базы не расставлены,
  троттл 5 с): `> AILLMInfantryRushMaxBaseDist` → close «normal build»;
  иначе ОДИН бросок `Percent_Chance(AIInfantryRushChance)` на дом за
  матч: YES → `AI_ApplyInfantryRushDoctrine` (режим 5) + лог
  «chance roll SUCCEEDED», NO → лог «chance roll FAILED - keeping the
  normal build order». Gейты `AIUseLLM`/`AILLMApplyStrategy` удалены -
  решение работает и без LLM.
- Старый LLM-путь (`LLMStrategy_RequestRushAnalysis` /
  `LLMStrategy_GetRushDecision` в LLMStrategist.cpp) стал недостижимым -
  оставлен как есть (dead code, нулевой риск).
- **AIBOOST.INI** (WorkshopContent + папка мода): ключ
  `AIInfantryRushChance=50` + комментарий у
  `AILLMInfantryRushMaxBaseDist` обновлён (решение больше не за LLM).
  Порог дистанции оставлен 32 (партия 14:49 была 34 - на такой карте
  раша по-прежнему не будет; поднять можно правкой INI).
- HouseClass layout не тронут: бросок одноразовый, latch через
  существующий `LLMStrategy_MarkRushProcessed`.

Собрано Release|Win32 (0 errors), задеплоено (1576960 байт, 31.12
15:11) + AIBOOST.INI, игра была закрыта.

### 6.10. Порог дистанции раша 32 → 40 (31.12, сразу после 6.9)

Пользователь: «надо чтобы был повышай порог» (на карте партии 14:49
базы были в 34 клетках - при пороге 32 раш даже не рассматривался).

- `AILLMInfantryRushMaxBaseDist`: 32 → **40** в WorkshopContent\
  AIBoost\CCDATA\AIBOOST.INI (+ копия в папку мода) и дефолты в
  RULES.H / RULES.CPP (Get_Int).

Собрано Release|Win32 (0 errors), задеплоено (1576960 байт, 31.12
15:28), игра была закрыта.

Собрано Release|Win32 (0 errors), задеплоено в папку мода (1583616 байт,
31.12 00:01), commit e0e3d656 запушен в origin/lmstudio. Проверка — T12.
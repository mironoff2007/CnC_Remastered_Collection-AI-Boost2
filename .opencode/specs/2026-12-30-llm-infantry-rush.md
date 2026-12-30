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
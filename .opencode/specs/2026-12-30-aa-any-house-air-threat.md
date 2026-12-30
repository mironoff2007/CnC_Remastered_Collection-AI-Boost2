# SPEC: Бот строит ПВО и ракетчиков при авиации ЛЮБОГО дома

- **Status:** IMPLEMENTED (30.12.2026, rev.2) — код написан, DLL собрана (Release|Win32) и задеплоена в папку мода; эмпирическая проверка в игре — следующий шаг.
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
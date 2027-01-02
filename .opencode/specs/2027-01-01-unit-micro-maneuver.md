# SPEC: Микро-маневр стрельбы танков бота — «клик по земле → вернуть атаку»

- **Status:** COMPLETE (раунд 4: 02.01.2027 — периодический drill для групп >= 2 танков; сборка OK, деплой)
- **Superseded:** 02.01.2027 механизм раундов 1–4 (move-stop / групповой залп) удалён как невидимый в игре; заменён SPEC-2027-01-02-fire-rate-micro (периодический retarget + сброс перезарядки)
- **Date:** 2027-01-01
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель (цитата пользователя 01.01)

Реализовать для бота (танки: Heavy/Mammoth/Medium Tank) микро-маневр стрельбы:
«клик по земле (Force-Fire / Move-Stop) → через 1–2 тика вернуть Assign_Target на
врага с MISSION_ATTACK», чтобы ускорить первый выстрел, обойти задержку
наведения/разворота или сбросить застывшее состояние атаки.

## 2. Анализ движка (всё проверено в коде)

### 2.1 Пайплайн стрельбы
- `UnitClass::AI` (UNIT.CPP:436): `Commence()` только при `!IsDriving` (:443) —
  переводит `MissionQueue → Mission` и сбрасывает `Timer=0; Status=0`
  (MISSION.CPP:340-356). `DriveClass::AI` (:447) → `Firing_AI()` каждый тик (:479)
  → `Rotation_AI()` (:491).
- `UnitClass::Firing_AI` (UNIT.CPP:858-903): `primary = What_Weapon_Should_I_Use(TarCom)`;
  `Can_Fire(TarCom, primary)`; FIRE_OK → `Fire_At`; FIRE_FACING →
  `SecondaryFacing.Set_Desired(Direction(TarCom))`; FIRE_CLOAKED → Uncloak.
- `UnitClass::Can_Fire` (UNIT.CPP:5132-5180): после `DriveClass::Can_Fire`:
  - FIRE_MOVING (:5147) — только если `Class->IsNoFireWhileMoving` (у обычных
    танков НЕТ: NoMovingFire=yes лишь у V2RL/ARTY/ANT1-3 в rules.ini);
  - FIRE_ROTATING (:5155) — `!IsFiring && IsRotating && Bullet->ROT==0`
    (станок «догоняет» движущуюся цель и может не доворачиваться — выстрел
    не происходит);
  - FIRE_FACING (:5174-5177) — `SecondaryFacing.Difference(dir) >= 8`
    (ствол не довёрнут).
- `TechnoClass::Can_Fire` (TECHNO.CPP:3255-3335): FIRE_REARM при `Arm != 0`
  (:3293) — перезарядка; FIRE_CANT для земли не-антиграунд оружием (:3286) —
  поэтому force-fire по земле для танков бесполезен.
- `Arm` — `CDTimerClass<FrameTimerClass>` (TECHNO.H:218), идиома проверки
  `Arm != 0` (TECHNO.CPP:3135/3293).

### 2.2 Приказы
- `MissionClass::Assign_Mission` (MISSION.CPP:376-388): ставит `MissionQueue`
  только если `order != Mission`. Реальный переключ — `Commence()` (только
  `!IsDriving`).
- `TechnoClass::Assign_Target` (TECHNO.CPP:3384-3415): early-return если
  `target == TarCom`; мёртвый объект → TARGET_NONE.
- `DriveClass::Assign_Destination` (DRIVE.CPP:582-632): early-return если
  `target == NavCom`; otherwise `FootClass::Assign_Destination` +
  `Start_Of_Move()` если `!IsDriving && Mission != MISSION_UNLOAD` (:629-631).
- `MISSION_STOP` — спящая миссия (Mission_Stop stub, MISSION.CPP:287), НЕ
  используем. «Клик по земле» = `Assign_Destination(клетка)` + `MISSION_MOVE`
  (эталон — игрок в EVENT.CPP:791-829).
- `FootClass::Mission_Attack` (FOOT.CPP:600-618) → `Approach_Target` (:922-1016):
  NavCom пересчитывается только при `!Target_Legal(NavCom) && (!In_Range || !IsLocked)`;
  поиск проходимой клетки: `Map[trycell].Is_Clear_To_Move(Speed, false, false,
  Map[Coord].Zones[MZone], MZone)` + `Map.In_Radar(trycell)` (:988).
- `DriveClass::Per_Cell_Process(PCP_END)` (DRIVE.CPP:855-866): по прибытии в
  клетку NavCom очищается → следующий `Mission_Attack` пересчитает позицию.

### 2.3 Диагноз «задержки/зависания»
Стоящий танк с легальным TarCom может не стрелять: (а) башня доворачивается
(FIRE_ROTATING/FIRE_FACING — transient, но при «догоняющем» наведении может
затянуться); (б) состояние атаки «застыло» (старый NavCom/старый DesiredFacing/
заскриптованная миссия). Ручной jitter игрока («клик по земле → снова attack»)
перезапускаетstate-машину миссии (Commence: Timer=0/Status=0), даёт танку
одношаговый доворот к врагу и свежий `Set_Desired` в Firing_AI.

## 3. Решения

- **Точка интеграции:** публичная `LLMStrategist_UnitMicroTick(HouseClass*)`
  (LLMStrategist.h), вызов из `HouseClass::AI` в блоке `if (!IsHuman)`
  (HOUSE.CPP после :1136, рядом с `LLMStrategist_UpdateDropAdvice`) — ВНЕ
  гейта `Rule.AIUseLLM`, работает и без LLM.
- **Типы:** фильтр `UNIT_HTANK` (Mammoth/4TNK), `UNIT_MTANK` (Heavy/3TNK),
  `UNIT_MTANK2` (Medium/2TNK) — по запросу пользователя.
- **Состояние:** статик-таблица `g_UnitMicro[HOUSE_COUNT][8]` (layout классов
  заморожен, HOUSE.H:438-444; паттерн g_HarvGuard :3623 — сырой указатель +
  валидация `StratObjectAlive` + `ID` + дом). Хранит: unit, unitId, target,
  phase (0=idle, 1=pause), pauseFrame, coolFrame. Сброс в
  `LLMStrategist_NewMatch` (паттерн s_BreachGem/s_FarmGem/s_FarmHarv :2938-2940).
- **Триггер (фаза A):** `Mission == MISSION_ATTACK` && `Target_Legal(TarCom)`
  && `!Is_Target_Cell(TarCom)` && `!IsDriving` (стоит) && `Arm == 0` (не рвать
  перезарядку) && `Can_Fire ∈ {FIRE_FACING, FIRE_ROTATING}`; skip: `Team`,
  `LLMStrategist_IsAmphibBoarder`, `StratIsHarvGuard`.
- **Фаза A (тик T):** `Assign_Target(TARGET_NONE)` + `Assign_Destination(соседняя
  проходимая клетка, приоритет в сторону врага)` + `Assign_Mission(MISSION_MOVE)`.
  Клетка: 8 соседей, score = скалярное произведение со знаком направления на
  врага; проверка `Map.In_Radar` + `Is_Clear_To_Move` (идиом FOOT.CPP:988);
  не равен текущему NavCom (иначе Assign_Destination — no-op).
- **Фаза B (тик T+2):** `Assign_Target(savedTarget)` + `Assign_Mission(MISSION_ATTACK)`.
  Если цель за паузу умерла — не возвращаем приказ (танк останется на одношаговом
  MOVE, ванильный AI перцелится). Валидация юнита перед фазой B (alive+ID+house).
- **Кулдаун:** 36 тиков (середина диапазона 30-45) на юнит после фазы B; слот
  держится до истечения кулдауна (антифлап).
- **Безопасность:** Move+Stop, НЕ force-fire — во время паузы юнит ничего не
  стреляет (нет огня по своим). `Arm` не трогается (микро только при `Arm == 0`).
- **Лог:** `StratLogInfo` «UnitMicro: house=%d issued=%d resumed=%d» с троттлом
  30 с на дом (паттерн :3698-3704), счётчики за окно.

## 4. Затрагиваемые файлы

| Файл | Изменение |
|---|---|
| `REDALERT/LLMStrategist.cpp` | struct `StratUnitMicro` + `g_UnitMicro` + константы перед `LLMStrategist_NewMatch` (:2938); helper `StratMicroNearCell` + `LLMStrategist_UnitMicroTick` после `StratUpdateHarvesterGuards` (:3752); сброс в `LLMStrategist_NewMatch` (:2998) |
| `REDALERT/LLMStrategist.h` | объявление `void LLMStrategist_UnitMicroTick(HouseClass* house);` после :171 |
| `REDALERT/HOUSE.CPP` | вызов `LLMStrategist_UnitMicroTick(this);` в блоке `!IsHuman` после :1136 |

## 5. Критерии приёмки

- R1: только не-игровые дома; только UNIT_HTANK/UNIT_MTANK/UNIT_MTANK2; только
  без Team/amphib/harv-guard.
- R2: пауза 2 тика, кулдаун 36 тиков на юнит; слоты не переполняются (max 8/дом,
  лишние танки пропускаются).
- R3: `Arm != 0` — микро не выдаётся (перезарядка не срывается).
- R4: фаза B валидирует юнит (alive/ID/house) и цель (Target_Legal); мёртвый
  юнит/цель не роняют игру и не оставляют висящих слотов.
- R5: состояние сбрасывается в `LLMStrategist_NewMatch`.
- R6: сборка Release/Win32 без ошибок; лог «UnitMicro» появляется в
  aiboost-action.log / aiboost-llm.log при бою танков.

## 6. Проверка

- `MSBuild REDALERT\RedAlert.vcxproj /p:Configuration=Release /p:Platform=Win32`
- Деплой по навыку build-deploy-mod; в игре — прогон с танковым боем, grep
  «UnitMicro» в aiboost-action.log / aiboost-llm.log.
- Коммит: только исходники (LLMStrategist.cpp/.h, HOUSE.CPP) + этот SPEC;
  dll/pdb не коммитить.

## 7. Раунд 2 (02.01.2027): видимость + по-юнитный лог

Пользователь: «Не заметил во время стрельбы танков чтобы они куда-то на долю
секунды переключались». Логи раунда 1 подтвердили работу (house 14/15,
`UnitMicro: issued=14 resumed=14` и т.п.), но пауза 2 тика (~130 мс) + шаг на
1 клетку не различимы глазом. Спросил пользователя — выбраны варианты 1+2.

### 7.1 Изменения
- **Пауза 2 → 12 тиков** (`STRAT_MICRO_PAUSE_FRAMES`, TICKS_PER_SECOND=15 →
  ~0.8 с): танк заметно останавливается, делает шаг и возобновляет атаку.
  Плата принята пользователем: первый выстрел задерживается на длину паузы.
- **Шаг 1 → 2 клетки** (`StratMicroNearCell`): приоритет — клетка в 2 клетках
  по направлению на врага, если проходимы И промежуточная, И конечная клетка;
  фолбэк — прежнее кольцо из 8 соседей (диагональ к врагу > бок > тыл). Проверка
  NavCom-коллизии сохранена (early-return Assign_Destination).
- **По-юнитный лог** (`StratLogInfo`, без геймплейных изменений):
  - выдача: `UnitMicro: house=%d %s tank ID=%d fire=%s -> step (%d,%d) target ID=%d resume in %ld ticks`
    (тип: Mammoth/Heavy/Medium; fire: FACING/ROTATING);
  - возврат: `UnitMicro: house=%d tank ID=%d resumed attack target ID=%d`.
  - ID цели хранится в слоте (`targetId`, берётся через `::As_Object` при
    выдаче) — лог возврата не зависит от жизни цели в момент T+12.
- Helper `StratMicroCellClear` (идиом FOOT.CPP:988) — дедупликация проверок
  проходимости.

### 7.2 Проверка раунда 2
- Сборка Release|Win32, деплой в папку мода (размер/время сверены).
- В игре: видна остановка+шаг танков при бою; в aiboost-action.log — построчные
  `UnitMicro` issue/resume с ID танков и клеток.

## 8. Раунд 3 (02.01.2027): групповой синхронный залп на уровне дома

Пользователь описал человеческий паттерн: «Игрок когда так делает, видно
поворот танков и стрельба их синхронизирована... у всех пауза, потом выстрел,
тыкаешь на другого врага, потом обратно, снова синхронный выстрел. Кликаю
обычно между целями или в пустое поле... Визуально это хорошо читается».
Раунд 2 был по-юнитный и рассинхронный — переделано на групповой приказ.

### 8.1 Изменения
- **Групповой триггер:** если ХОТЯ БЫ ОДИН стоящий танк дома «отстаёт»
  (`Can_Fire` = FIRE_FACING/FIRE_ROTATING — группа собирается стрелять, но не
  синхронно), джитк получают ВСЕ Eligible-танки дома в ОДИН тик (включая тех,
  кто мог бы стрелять сейчас — синхронность и есть цель).
- **Фаза B — один тик на всю группу:** `resumeFrame` в `g_MicroGroup[HOUSE_COUNT]`;
  все члены паузы получают `Assign_Target(saved)+MISSION_ATTACK` одновременно →
  синхронный залп; затем кулдаун дома 90 тиков (~6 с) вместо по-юнитного.
- **Слоты:** `STRAT_MICRO_SLOTS` 8 → 16 (волна больше 8 танков); из слота убраны
  `pauseFrame`/`coolFrame` (время живёт в групповом состоянии).
- **Лог:** по-юнитные строки выдачи (`delayed`/`ready`, тип, клетка шага, ID
  цели) + строки возврата + сводки группы:
  `GROUP pause issued=N resume in 12 ticks` / `GROUP resumed N tank(s)`.
  Старый 30-с агрегатный лог убран (групповые строки достаточны).
- `StratMicroNearCell`/`StratMicroCellClear` без изменений (шаг 1–2 клетки к
  своему врагу). Skip-условия (Team/amphib/harvGuard/Driving/Arm) без изменений.

### 8.2 Проверка раунда 3
- Сборка Release|Win32 — 0 errors; DLL 1600512 bytes, 05:00, задеплоена
  (размер/время сверены).
- В игре: при танковом бою группа танков дома должна видимой паузой
  (~0.8 с) синхронно останавливаться/шагивать и возобновлять атаку одним
  тиком; в логе — `GROUP pause`/`GROUP resumed` на дом раз в ~6+ с.

## 9. Раунд 4 (02.01.2027): периодический drill — «не заметил разницы»

Пользователь: «проанализируй не заметил разницы». Анализ логов за 02.01
(10:46–10:51, матч):
- Крашей нет (crash-log чист), механизм жив: pause/resume сходятся.
- **14 групповых пауз: 12 × issued=1, 1 × issued=2, 1 × issued=3.**
  Т.е. «группа» почти всегда = ОДИН танк → визуально неотличимо от
  по-юнитного джиттера раунда 2.
- Причина: триггер требует `anyDelayed` (отстающий танк) — редкий момент;
  когда он наступает, остальные танки дома обычно `IsDriving` / `Arm!=0` /
  в `Team` / не на ATTACK → в группу не попадают. Плюс кулдаун дома 90 тиков.

### 9.1 Изменения
- **Периодический drill:** когда кулдаун дома истёк и есть **>= 2 eligible
  стоящих танков** — вся группа drill-ится СИНХРОННО без ожидания
  «отстающего» танка (`if (count == 0) return; if (!anyDelayed && count < 2)
  return;`). Одиночный танк джиттит только по старому триггеру (исходный фикс
  первого выстрела сохранён).
- **Диагностика в логе:** строка паузы теперь
  `GROUP pause issued=N (eligible=M delayed=K) resume in 12 ticks` — видно,
  сколько танков нашлось и сколько из них «отставали».
- Кулдаун/пауза/слоты/фильтры без изменений (90/12/16, skip Team/amphib/
  harvGuard/Driving/Arm).

### 9.2 Проверка раунда 4
- Сборка Release|Win32, деплой (размер/время сверены).
- В игре: во время боя группы >= 2 танков дома должны синхронно
  pause+шаг+залп раз в ~6 с; в логе `GROUP pause issued>=2 (eligible=... )`.
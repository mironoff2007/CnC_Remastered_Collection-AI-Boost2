# SPEC: LLM-план тактик поддержки к моменту строительства радара (Phase 1: USSR)

- **Status:** Phase 0 (bugfix) — реализован и задеплоен 2026-12-24; Phase 0b (триггер обороны) — реализован и задеплоен 2026-12-24; Phase 0c (гейт пехоты) — реализован и задеплоен 2026-12-24; Phase 0d (казармы phase-гейта + денежный резерв) — реализован 2026-12-24, проверен в игре (матч 24.12 11:35: POWR → BARR → PROC → WEAP в верном порядке); Phase 0e (спам танков: второй war factory — фаза 5, CRITICAL) — реализован 2026-12-24, сборка/деплой; Phase 1 (план тактик) — реализован и задеплоен 2026-12-24, ожидает игрового теста
- **Date:** 2026-12-23
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 0. BUGFIX (фаза 0, выполняется ПЕРЕД планом тактик)

**Симптомы (отчёт пользователя):** ИИ-бот построил 4 барака, ни одного
оре-завода (refinery), «завис» на собачьей будке — ставит её и продаёт по кругу.
Ожидаемый порядок: 1 барак → ore refinery → war factory → dock → радар.

### 0.1 Корневые причины (подтверждены чтением кода)

**B1. `IsTiberiumShort` — липкий флаг, никогда не сбрасывается.**
- Ставится в `true` только в `UNIT.CPP:3324` (harvester не нашёл руду в радиусе
  скана и не имеет archive target → `House->IsTiberiumShort = true`).
- Сброс в `false` существует ТОЛЬКО в конструкторе дома (`HOUSE.CPP:555`).
  Больше нигде по коду (проверено grep по всем 11 обращениям).
- Последствия: один раз сработавший флаг **до конца матча** блокирует:
  - очередь refinery (`HOUSE.CPP:7071`: условие `!IsTiberiumShort`) →
    «ни одного ore»;
  - производство harvester'ов (`HOUSE.CPP:8094`: `!IsTiberiumShort`) →
    даже при наличии refinery income не появляется;
  - `hasincome` (`HOUSE.CPP:6985`) → денежный гейт `(money > cost || hasincome)`
    перестаёт пропускать постройки при низком балансе.

**B2. Очереди barracks/tent и kennel НЕ гейтятся жёстким билд-порядком.**
- `AI_BuildOrderBlocked` корректно описывает фазы для barracks/tent
  (`HOUSE.CPP:10583-10586`: первый = фаза 2, остальные = DONE) и kennel
  (`:10597-10600`, default → DONE), НО блокировки-очереди эти гейты не вызывают:
  - kennel `HOUSE.CPP:7026` — нет `AI_BuildOrderBlocked`;
  - barracks `HOUSE.CPP:7037` — нет;
  - tent `HOUSE.CPP:7052` — нет.
  (Refinery `:7069`, war factory `:7209`, dock `:7310/:7332`, repair `:7406`,
  radar `:7419`, tech `:7530/:7543` — гейты есть.)
- Итог: дополнительные бараки/tents (до `AIBarracksLimit`, дефолт до 5,
  `HOUSE.CPP:11672`) и будка ставятся в фазах 1–4 → «4 барака».

**B3. Цикл «построил-продал будку» (следствие B1+B2).**
- Нет refinery → нет harvester'ов → баланс падает;
  `Check_Raise_Money` (`HOUSE.CPP:6198`): `money < 1400 && harvester == 0` →
  urgency LOW.
- `AI_Raise_Money` (`HOUSE.CPP:6725`) продаёт первым `STRUCT_KENNEL`
  (URGENCY_LOW; комментарий Mini Franki «If selling loop happen, use this»).
- Очередь будки (B2) сразу ставит новую с URGENCY_HIGH (`:7031`, when < 1) →
  бесконечный цикл «поставил- удалил».

### 0.2 Исправления

**F1 (B1).** Сбрасывать `IsTiberiumShort = false` в момент, когда harvester
успешно нашёл руду: ветка `Goto_Tiberium(...)` success в `UNIT.CPP:3297-3303`
(перед `Status = HARVESTING`). additionally — при постройке refinery/harvester
сбрасывать флаг в доме (страховка). Флаг снова становится временным, как задумано.

**F2 (B2).** Добавить гейт жёсткого ордера в очереди:
- `HOUSE.CPP:7026`: `if (BQuantity[STRUCT_KENNEL] < AIDogKennelLimit && !AI_BuildOrderBlocked(STRUCT_KENNEL))`;
- `HOUSE.CPP:7037`: `... && !AI_BuildOrderBlocked(STRUCT_BARRACKS)`;
- `HOUSE.CPP:7052`: `... && !AI_BuildOrderBlocked(STRUCT_TENT)`.
Поведение: первый барак/tent — только в фазе 2 (после power); дополнительные
барак/tent и kennel — только после всех фаз 1–8 (DONE), т.е. после радара/тех/
воздушной инфраструктуры. Это в точности порядок пользователя:
барак → ore → завод → док → (…фаза 6–8…) → радар → всё остальное (вкл. будку
и доп. барaki).

**F2b (B2, дополнительная дыра — найдена при дообследовании).** Блок LLM-
макростратега `HOUSE.CPP:7613-7641` (`LLMPreferredStructures`) СТАВИТ
barracks/tent/dock/tech/оборону через голову жёсткого ордера: URGENCY_HIGH,
лимит 2 для barracks/tent, БЕЗ вызова `AI_BuildOrderBlocked` (в отличие от
CRITICAL-блока `:7656`, который уже гейтится по `AI_Build_Order_Phase() >= DONE`).
Фикс: в цикле `:7620-7640` добавить `if (AI_BuildOrderBlocked(st)) continue;` —
тогда LLM-директивы тоже подчиняются фазам 1–8 (dock-фаза 5 при navy-директиве
продолжит работать: гейт для dock = `phase < 5`, а фаза 5 наступает по
`AILLMNavyDecision`, т.е. не блокируется, если LLM уже решил строить флот;
barracks/tent при have≥1 → DONE → блокируются до конца ордера).
Без F2b фикс F2 неполон: периодический стратег может добрать второй барак
даже с закрытой chungей очередью.

**F3 (B3, защита).** Не менять список продаж (он корректен: будка — первая
жертва). После F1+F2 экономика восстанавливается и sell-loop не запускается.
Дополнительно: в `Check_Raise_Money`/`AI_Raise_Money` ничего не трогаем.

### 0.3 Критерии приёмки фаза-0

- **R0.1.** В skirmish СССР-ИИ строит строго: power → 1 barrack/tent →
  refinery → war factory → (dock если LLM просит) → … → радар.
  *AC:* в `aiboost-action.log` / визуальный осмотр: ни один kennel/доп. barak не
  появляется до завершения фаз 1–8.
- **R0.2.** Harvester строится и фармит; `IsTiberiumShort` не блокирует
  refinery/harvester после первого успешного скана руды.
  *AC:* у ИИ есть ≥1 harvester через первые N минут; refinery ≥ 1.
- **R0.3.** Нет цикла «построил-продал будку»: в логе нет чередующихся
  build/sell kennel-событий.
  *AC:* `BQuantity[STRUCT_KENNEL]` монотонен до фазы DONE; sell-событий будки
  нет.
- **R0.4.** Регрессия: rush-доктрины (AIPersonalStrategyMode 3/4/5) не
  затронуты (гейт их и так пропускает, `HOUSE.CPP:10560`).
  *AC:* режимы 3/4/5 строят как прежде.

### 0.4 Фаза 0b — триггер обороны (реализовано и задеплоено 2026-12-24)

Симптом от пользователя: ИИ в начале игры строил пехоту/огненные вышки,
продавал и перестраивал их несколько раз и «завис» — весь баланс уходил в
оборону, не оставаясь на ore refinery.

Причина: proactive-записи обороны в boost-цепочке (`AI_Building`) — единственные
поставщики Defense-зданий (`Check_Build_Defense` — ванильная заглушка, всегда
URGENCY_NONE) — не были закрыты фазовым гейтом и ставились в очередь по
условию `cost < money || hasincome`, т.е. тратили стартовые деньги до
refinery и порождали цикл build→sell (AI_Raise_Money/Power продаёт
pillbox/flame/turret/tesla)→rebuild.

Исправление («триггер ставить ли вышки в начале игры», пока = ОТЛОЖЕНО):

1. `AI_BuildOrderBlocked`: defensive-структуры (PILLBOX, CAMOPILLBOX,
   FLAME_TURRET, TURRET, TESLA, SAM, AAGUN) отображены в `stPhase = 4` —
   проактивная оборона разрешена только после первой руды (фазы 1–3
   заблокированы). Rush-доктрины 3/4/5 по-прежнему обходят гейт (ранний
   return), R0.4 не нарушен.
2. Все 7 записей обороны получили `!AI_BuildOrderBlocked(...)` и требование
   РЕАЛЬНЫХ денег (убран `|| hasincome`) — оборона строится только на свободный
   кэш и не доедает деньги фаз 4–8.
3. Огненным вышкам — капы: максимум 3 до второй руды
   (`BQuantity[STRUCT_REFINERY] < 2 → cap 3`), дальше — динамический
   `AIFlameTurretLimit` («2–3 максимум на старте, остальные позже»).

AC (R0.5): в skirmish до появления refinery у ИИ нет ни одного
pillbox/camo/flame/turret/tesla/SAM/AAGUN; после refinery вышки ≤ 3 до второй
руды; нет чередующихся sell/rebuild событий оборонительных зданий до фазы DONE.

### 0.5 Фаза 0c — экономический гейт пехоты (реализовано и задеплоено 2026-12-24)

Симптом (лог `aiboost-action.log` / `aiboost-llm.log`, игра 24.12 10:54–10:59):
после фикса обороны ИИ «не поставил оборонитель и завис, больше не строил».
Лог показал: house 13 (USSR) построил только POWR + BARR, дальше — непрерывный
спам пехоты (E1/E2/E3/E6) до конца партии; refinery / war factory / harvester /
MCV не построены НИ РАЗУ; `credits=4`, 0 юнитов (пехота погибала).

Причина: ванильный `AI_Infantry` строит пехоту «под команды» (team
reinforcement flood) и выкашивает весь кэш: запись refinery в boost-цепочке
требует `money > $1400 || hasincome`, `hasincome` ложен без refinery+harvester,
harvester требует war factory, factory — тех же денег → жёсткий deadlock.
(Гейт обороны фаза 0b не при чём: вышки отложены намеренно, до фазы 4.)

Исправление: в `AI_Infantry` (HOUSE.CPP, после AIMaxInfantryNr-проверки) —
экономический гейт: пока `UQuantity[UNIT_HARVESTER] == 0` и
`AI_Build_Order_Phase() < AI_BUILD_ORDER_DONE` и `!IsTiberiumShort` и
`IQ >= Rule.IQHarvester` — пехота не строится вовсе; кэш копится на
refinery → war factory (CRITICAL) → harvester → доход, после чего гейт
автоматически открывается. Rush-доктрины 3/4/5 не затронуты (фаза = DONE,
гейт неактивен, R0.4); дома без harvester-способности (низкий IQ) retaining
ванильный флуд вместо полной заморозки. Образец — уже существующий dock-reserve
в `AI_Unit` (~:8090).

AC (R0.6): в skirmish у ИИ сначала появляются REFN и WEAP (без пехотного
флуда), затем harvester и доход; пехота возобновляется только после первого
harvester; `credits` не сидят на нулях до появления refinery.

### 0.6 Фаза 0d — казармы phase-гейта + денежный резерв (реализовано 2026-12-24)

Симптом (отчёт пользователя после игры 24.12 10:54–10:59, лог
`aiboost-action.log`): «после барака не строит обогатитель; бот должен держать
запас денег на его постройку, не спускать всё в пехоту, на фактори тоже должно
хватить».

**Корневая причина B4 (подтверждена логом): фазовая функция считала не тот тип
казармы для советских фракций.**
- `AI_Build_Order_Phase` (коммит 161e0ea8): `barrHave = soviet ? BQuantity[STRUCT_TENT]
  : BQuantity[STRUCT_BARRACKS]` — для СССР считался только STRUCT_TENT.
- Фактически в этом контенте ИИ строит STRUCT_BARRACKS («BARR») для любой
  фракции: лог всех записанных матчей — `Production_Begun: BUILDING=BARR`
  (house 13, USSR, 24.12 10:54:25), `BUILDING=TENT` — **0 событий за все игры**.
- Итог для СССР: фаза 2 (казармы) никогда не завершалась → refinery (фаза 3),
  war factory (фаза 4) и всё остальное вечно заблокировано `AI_BuildOrderBlocked`
  → бот: power + барак → только пехота (до DLL с 0c) или полная заморозка (после
  0c). Ровно «после барака не строит обогатитель».
- Сопутствующая дыра: в `AI_BuildOrderBlocked` case STRUCT_BARRACKS/STRUCT_TENT
  проверял `BQuantity[st]` ПО ТИПУ — дом с BARR мог поставить ещё и TENT как
  «первую казарму» (трата денег, задержка refinery).

**Исправления:**
1. `AI_Build_Order_Phase`: `barrHave = BQuantity[STRUCT_BARRACKS] +
   BQuantity[STRUCT_TENT]` — обе типологии для всех фракций (совпадает с гейтом
   producer'а в `AI_Infantry`).
2. `AI_BuildOrderBlocked`: case BARRACKS/TENT считает `anyBarracks` (сумма обеих
   типологий) — «первая казарма» = любая; вторая (любого типа) — только после DONE.
3. **Денежный резерв (прямое требование пользователя):** новый
   `HouseClass::AI_EconomyReserve()` (HOUSE.H/HOUSE.CPP) — сколько денег дом
   обязан держать, пока жёсткий ордер ещё должен первый refinery / первый war
   factory и нет ни одного harvester'а (дохода):
   `резерв = Cost(REFINERY) [если AIRefineryLimit > 0 и refinery < 1] +
   Cost(WEAP) [если AIWarFactoryLimit > 0 и WEAP < 1]` («на фактори тоже должно
   хватить»). Резерв обнуляется, когда: есть harvester (refinery при завершении
   даёт бесплатный harvester — `Grand_Opening`, BUILDING.CPP:3114–3156, → доход
   пошёл), ордер завершён (DONE), rush-доктрина 3/4/5, человек, или
   `IsTiberiumShort` (копить на постройку, которая и так не может стать в очередь,
   смысла нет).
4. Применение резерва (пол = запрет тратить ниже): `AI_Infantry` — пехота не
   строится при `Available_Money() <= AI_EconomyReserve()` (дополняет заморозку
   0c, закрывая её escapes: дома с IQ < Rule.IQHarvester и любые будущие траты);
   `AI_Unit` — тот же пол рядом с dock-reserve (страховка: танки/MCV не доедают
   деньги на перестройку экономики, если refinery/factory уничтожены рано).

Почему этого достаточно вместе с существующими гейтами: очередь зданий жёстко
фазовая (фаза 2 → только power + первая казарма; фаза 3 → refinery; фаза 4 →
WEAP), оборона — с фазы 4 и только на реальный кэш (0b), LLM-макростратег —
через `AI_BuildOrderBlocked` (F2b), юниты без war factory не строятся вовсе
(ранний return в `AI_Unit`). Единственный источник слива кэша до дохода была
пехота — она закрыта заморозкой 0c + резервным полом.

AC (R0.7): в skirmish СССР-ИИ строит power → казарму → **refinery** (кэш до
постановки в очередь не опускается ниже стоимости refinery+WEAP) → war factory →
harvester (бесплатно с refinery) → доход; пехотного флуда до первого harvester'а
нет; после harvester'а пехота/танки возобновляются. `BQuantity[STRUCT_TENT]` у
ИИ может быть 0 — фаза 2 всё равно завершается (считается любая казарма).

### 0.7 Фаза 0e — спам танков после war factory (реализовано 2026-12-24)

Требование пользователя: «СДЕЛАЙ ЧТОБЫ С ПОЯВЛЕНИЕМ ФАКТОРИ НАЧАЛ СПАМИТЬ
АКТИВНО ТАНКИ».

Симптом (лог `aiboost-action.log`, матч 24.12 11:35–11:40 на DLL с фазой 0d):
- билд-порядок заработал: POWR → BARR → PROC → WEAP → PROC#2 → HARV×2 → далее
  3TNK каждые ~11.7 с (фаза 0d подтверждена);
- НО за весь матч — только ОДИНАРНЫЙ war factory: второй ни разу не поставлен в
  очередь; construction yard съеден 8×APWR (naval-цепочка к воде), 6×FTUR,
  4×TSLA, 4×SILO, 1×SPEN;
- пехотный флуд продолжался (75 пехоты vs 20 юнитов), но кредиты не были узким
  местом (6955 на конец матча) — танки factory производил непрерывно.

**Корневая причина B5: второй war factory стоял в фазе 8 — за доком (5), второй
рудой (6) и repair bay (7), и никогда не разблокировался.**
- LLM потребовал dock (SPEN) → фаза 5 держалась долго (naval-цепочка APWR).
- Repair bay (фаза 7, `AIRepairBayLimit=2`) не строился ВЕЧНО: его
  URGENCY_HIGH проигрывал tie-break со строгим `>` (HOUSE.CPP:7906 — при равной
  срочности побеждает ПЕРВЫЙ в списке BuildChoice; flame turret аллоцируется
  раньше repair bay) → фаза 7 не завершалась → фаза 8 заблокирована.
- Даже достигни фазы 8, вторая factory имела URGENCY_MEDIUM (prio=1, have=1) →
  проиграла бы HIGH-вышкам в любом случае.

**Исправления:**
1. `AI_Build_Order_Phase`: **вторая war factory — новая фаза 5** (сразу после
   первой, до дока / второй руды / repair bay); dock → 6, вторая руда → 7,
   repair bay → 8. Каждая дополнительная factory умножает производство танков —
   прямое выполнение требования «спамить активно танки».
2. `AI_BuildOrderBlocked`: case STRUCT_WEAP — доп. factories ждут фазу 5
   (`phase < 5`); case REFINERY 6→7, dock 5→6, REPAIR 7→8.
3. Очередь war factory (HOUSE.CPP ~7246): **вторая factory (have==1,
   limit>1) — URGENCY_CRITICAL** с тем же brownout-гейтом (`Power > Drain +
   AIPowerPlus`), что и первая. CRITICAL побеждает HIGH-вышки/repair bay;
   tie-break CRITICAL (силос при полном хранении → WEAP → прочее) сохраняет
   приоритет силоса над factory.
4. Naval-цепочка гейты `AI_Build_Order_Phase() == 5` → `== 6` (3 места: очередь
   цепочки ~7325, HIGH tie-break ~7989, `AI_Naval_Expansion` ~11076) — цепочка
   power-plant'ов к воде ждёт теперь и вторую factory.

R0.4 (регрессия rush-доктрин): режимы 3/4/5 имеют `AIWarFactoryLimit = 0` →
очередь factory не формируется вовсе → правка недостижима; режим 6 (tank rush,
limit 5) — только усилен (вторая factory CRITICAL); режим 7 (limit 1) — без
изменений (`have==1 && limit>1` ложно).

AC (R0.8): в skirmish после завершения ПЕРВОГО WEAP вторая factory ставится в
очередь в течение ~1 минуты (`AI_Building DECISION ... building=2,
urgency=CRITICAL`, затем второй `Production_Begun: BUILDING=WEAP`); производство
танков factory непрерывно; dock / вторая руда / repair bay строятся ПОСЛЕ второй
factory; rush-доктрины 3/4/5 не изменились.

---

## 1. Цель

К моменту начала строительства радара (первая постройка фазы «всё остальное» после
жёсткого билд-ордера 1 power → 2 barracks → 3 refinery → 4 war factory → 5 второй
war factory (спам танков, фаза 0e) → 6 dock (если LLM просит) → 7 второй refinery →
8 repair bay)
LLM делает **one-shot оценку перспектив игры** и выбирает **приоритет тактик поддержки**:

1. **TANYA_DROP** — быстрая высадка Тани: нужны helipad + техцентр; ЛЛМ обязана
   оценить ПВО/оборону врага у главной базы (огненные вышки/турели, ПВО, теслы,
   собаки у базы), т.к. Chinook уязвим.
2. **MIG_SQUAD** — быстро 6 мигов (Rule.AIStrikeWaveMin = 6) **без техцентра**
   (airstrip → волна из 6 MiG).
3. **NAVAL_PUSH** — пуш флотом: ракетная подлодка (USSR) или крейсер (Allies,
   phase 2); нужен техцентр + dock. **Для USSR учитывать отсутствие юнитов
   Aftermath**: если ракетная подлодка не построима (Can_Build = false) — тактика
   запрещена.

Решение — единый упорядоченный список приоритетов (rank 1..3), действующий до
конца матча (не флэпается, в отличие от периодического стратегом-директивы).

## 2. Текущее состояние (результат анализа кода)

| Что | Где |
|---|---|
| Жёсткий билд-ордер, фазы 1–8, `AI_Build_Order_Phase` | `REDALERT/HOUSE.CPP:10503`, гейт `AI_BuildOrderBlocked` `:10557` |
| Радар ставится в фазе DONE, URGENCY_HIGH | `HOUSE.CPP:7419` |
| Стратегическая цепочка radar → tech → helipad/airstrip (URGENCY_CRITICAL) | `HOUSE.CPP:7656–7744` |
| Air-wing гейт `airWingExpand` / `AirWingExpansionAllowed` | `HOUSE.CPP:6990`, `LLMStrategist.cpp:1666` |
| Волна из 6 самолётов (`AIStrikeWaveMin` default 6) | `RULES.CPP:572`, `LLMStrategist_StrikeWaveSize` `LLMStrategist.cpp:1917` |
| One-shot useNavy анализ (паттерн: worker + cooldown + retry 5s) | `HOUSE.CPP:11144`, `LLMStrategy.cpp:977` |
| Периодический макростратег (директивы, 9 стратегий, hold 90s) | `LLMStrategist.cpp` (snapshot `:1050`, prompt `:1108`, worker `:1356+`) |
| State JSON стратегом (`my_state`/`enemy_state`, агрегаты ПВО/турелей) | `LLMStrategist.cpp:981` |
| Tanya-drop флаги (helipad cap 1 СССР, Chinook/Tanya) | `HOUSE.CPP:7458–7494`, `LLMStrategist_WantsTanyaDrop` |
| Флот: CRUISER_SIEGE → VESSEL_CA, fallback VESSEL_MISSILESUB | `HOUSE.CPP:8460–8468` |
| Dock-фаза только при `AILLMNavyDecision` USE/ONLY (`LLMDemandsDock`) | `HOUSE.CPP:7252`, фаза 5 `:10528` |
| Корабли: VESSEL_SS, VESSEL_MISSILESUB (Aftermath), VESSEL_CA | `DEFINES.H:1676–1695` |
| Конфиг `[AIBoost]`/MOREQOL в rules INI | `RULES.CPP:528–595` |

Вывод: вся инфраструктура (волна 6 самолётов, Tanya-drop, флот, жёсткий ордер)
уже есть. **Не хватает именно решения «какая тактика поддержки приоритетна»,
принятого ЛЛМ один раз к моменту радара, и Consumption этого решения в гейтах
строительства/производства.**

## 3. Scope

### Phase 1 (этот SPEC, реализация)

- Только дома `ActLike == HOUSE_USSR/HOUSE_UKRAINE/HOUSE_BAD`.
- Три тактики: `TANYA_DROP`, `MIG_SQUAD`, `NAVAL_PUSH` + ранжирование 1..3.
- Триггер: начало строительства радара (`BQuantity[STRUCT_RADAR] >= 1`),
  one-shot на дом на матч.
- Для Allied-домов запрос не отправляется (лог «skipped, phase 2»), поведение
  прежнее.

### Phase 2+ (только документировано, НЕ реализуется сейчас)

- Allies: `LONGBOW_SQUAD` (6 Longbow вместо мигов).
- Allies: хроно-тактики через Chronosphere: телепорт MCV в другую зону →
  вторая база с атакой; телепорт любого юнита (кроме пехоты) в тыл; утопление
  вражеского юнита (телепорт в воду).
- `SECOND_BASE`: repair depot (fix) → второй MCV (существующие настройки
  `AIAllowLastMCVToDoSecondBase`, `AIAllowMoreMCVsToExtraBase`), ускорение
  стройки, подстраховка, стройка в другой зоне.
- Дизайн ранжированного плана сделан фракционно-нейтральным, чтобы phase 2
  добавлялась только расширением allowed-set и промпта.

## 4. Дизайн

### 4.1 Триггер (HOUSE.CPP)

В `HouseClass::AI()` (рядом с `AI_UpdateLLMNavyAnalysis`, `:989–995`):

```
if (!IsHuman && Rule.AIUseLLM && soviet_faction &&
    BQuantity[STRUCT_RADAR] >= 1 &&                       // радар в постройке/построен
    !LLMStrategist_RadarPlanRequested(this))              // one-shot per house per match
    LLMStrategist_RequestRadarTacticPlan(this);
```

Состояние «запрошено» живёт в модуле LLMStrategist (массив на дом + match_id),
**без новых членов HouseClass** (HOUSE.H не трогаем). Сброс — в
`LLMStrategist_NewMatch`.

### 4.2 Запрос (LLMStrategist.cpp)

- Снапшот переиспользует `StratBuildSnapshot` (карта 256x256 + зум базы
  врага + state JSON) — PNG кодируется в фоне через `StratEncodePng`.
- Отдельный one-shot worker thread (паттерн `LLM_Navy_Thread_Proc`), НЕ общий
  mailbox периодического стратегом (избегаем конфликтов и флэпа).
- HTTP через существующие `LLMStrategy_BuildChatBody` / `LLMStrategy_HttpPost` /
  `LLMStrategy_ExtractAssistantContent`.
- Ошибка/таймаут → retry через 5s (макс. 3 попытки), затем отказ с WARN:
  базовый билд-ордер продолжает работать дефолтной цепочкой (`:7656`).
- Гейм-поток никогда не блокируется.

### 4.3 Расширение state JSON (`StratBuildStateJson`,共享 с периодическим стратегом)

Добавить (не ломая существующие поля):

- `phase`: `"midgame_radar"`.
- `my_state.can_build_tanya`, `can_build_mig`, `can_build_missile_sub`,
  `can_build_cruiser` — через `Can_Build(...)` на момент запроса.
- `my_state.navy_decision`: `"use_navy" | "only_navy" | "ground_only" | "unknown"`
  (из `AILLMNavyDecision` запрашивающего дома).
- `enemy_state` — разбивка вместо/помимо агрегатов: `tesla_count`,
  `flame_turret_count`, `aa_site_count` (SAM/AAGUN), `rocket_infantry_count`,
  `dogs_near_base` (уже есть).

### 4.4 Промпт (новый, в LLMStrategist.cpp)

Системный текст описывает три тактики с предпосылками и правилами оценки:

- TANYA_DROP: нужны helipad + техцентр + Chinook + ТЯня; оценивать ПВО врага
  (фиолетовые круги на зуме + `aa_site_count`, `rocket_infantry_count`) и
  собак у базы; при тяжёлом ПВО — понижать приоритет.
- MIG_SQUAD: airstrip + волна ≥ `AIStrikeWaveMin` (6) MiG; быстро, без
  техцентра; базовый вариант для СССР.
- NAVAL_PUSH: только если `can_build_missile_sub` (иначе ЗАПРЕЩЕНО выбирать),
  `navy_decision != ground_only`, есть вода/подходы; нужны техцентр + sub pen.
- Вернуть ранжированный список всех трёх тактик.

Схема ответа (строгий JSON, без markdown):

```json
{"plan":[{"tactic":"TANYA_DROP","priority":1},
         {"tactic":"MIG_SQUAD","priority":2},
         {"tactic":"NAVAL_PUSH","priority":3}]}
```

### 4.5 Парсинг и валидация

- Имена тактик — против allowed-set фракции (phase 1: soviet set).
- Тактика недоступна (`can_build_missile_sub=false` для NAVAL_PUSH и т.п.) →
  отклоняется с WARN в лог, ранги сжимаются.
- Дубликаты/пропуски → добор дефолтом (MIG_SQUAD — baseline СССР).
- Итог: до 3 ранжированных кодов; publication в атомики + лог
  `aiboost-llm.log` (полный ответ и итоговый план).

### 4.6 Consumption (гейты в HOUSE.CPP)

Новые hot-path запросы (атомики, без аллокаций, как остальные):

```
bool LLMStrategist_RadarPlanActive(void);
int  LLMStrategist_RadarPlanRank(int tactic_code);   // 1..3, 0 = нет в плане
```

Точки внедрения:

1. **Стратегическая цепочка** (`HOUSE.CPP:7656–7744`): порядок
   radar → tech → helipad/airstrip/dock определяется рангом rank 1:
   - TANYA_DROP → `want_tech = true`, `want_transport = true`
     (техцентр + helipad раньше airstrip);
   - MIG_SQUAD → `want_air_combat = true`, `want_tech = false`
     (airstrip без техцентра — «быстро 6 мигов»);
   - NAVAL_PUSH → `want_tech = true` + demand dock (см. п.2).
2. **Dock**: `LLMDemandsDock` (`:7252`) расширяется:
   `|| (plan rank 1 == NAVAL_PUSH)` — иначе sub pen не встанет при
   `navy_decision = ground_only` с карты-старт.
3. **Производство Tanya**: `LLMStrategist_WantsTanyaDrop()` возвращает true
   также когда план активен и rank 1 == TANYA_DROP (существующие гейты
   `:7459/:7483/:11505` подхватят).
4. **Air-wing**: `LLMStrategist_AirWingExpansionAllowed` (`:1666`) допускает
   расширение, когда план активен и rank 1 == MIG_SQUAD (иначе гейт закрыт
   экономикой) — волна добирается до `StrikeWaveSize()`.
5. **Корабли**: блок CRUISER_SIEGE (`:8460`) дополняется: если план активен и
   rank 1 == NAVAL_PUSH — для СССР приоритет VESSEL_MISSILESUB (fallback
   VESSEL_CA, как уже есть).

Приоритет источников: **план задаёт приоритет строительства/производства**
(постоянный, one-shot), **периодическая директива — приказы армии** (текущая
механика не меняется). Конфликт (например, директива DEFEND, план — NAVAL_PUSH)
разрешается в пользу плана для билд-гейтов.

### 4.7 Конфиг

Новых ключей INI не добавляем: используем `AIUseLLM`, `AILLMApplyStrategy`
(гейт применения), `AILLMDebug`, `AILLMSendMapImage`, `AILLMTimeoutMs`,
`AIStrikeWaveMin` (=6 — «шесть мигов» уже правило). RULES.CPP не трогаем.

### 4.8 Сброс / жизненный цикл

- `LLMStrategist_NewMatch` — обнуление плана и флага «запрошено» (все дома).
- `LLMStrategy_Reset` — без изменений.
- Директива матч-id валидация — по образцу существующего кода.

### 4.9 Логирование

- `aiboost-llm.log`: запрос (state JSON, availability, image_sent), полный
  ответ LLM, итоговый ранжированный план, все отклонения/демерджи.
- `aiboost-action.log` (AILog, AI_MOD_LLM): триггер, публикация плана,
  изменения гейтов (какая тактика rank 1 и что включилось).

## 5. Требования (с критериями приёмки)

- **R1. Триггер.** При постройке радара у советского ИИ-дома с `AIUseLLM=1`
  отправляется ровно один запрос плана на дом на матч.
  *AC:* в `aiboost-llm.log` одна секция запроса на дом за матч; повторных
  запросов нет; Allied-дом не отправляет (строка «skipped: allies, phase 2»).
- **R2. Состав решения.** Ответ содержит три ранжированные тактики из
  {TANYA_DROP, MIG_SQUAD, NAVAL_PUSH}; недоступная тактика отклоняется.
  *AC:* при `can_build_missile_sub=false` NAVAL_PUSH не появляется в итоговом
  плане (WARN в логе); ранги 1..3 без пропусков.
- **R3. Consumption TANYA_DROP.** rank 1 → техцентр и helipad ставятся раньше
  airstrip; Chinook/Tanya в производстве.
  *AC:* в action-log «strategic target» показывает tech → helipad до airstrip;
  helipad СССР ≤ 1.
- **R4. Consumption MIG_SQUAD.** rank 1 → airstrip без техцентра; волна
  MiG ≥ `AIStrikeWaveMin` (6) до запуска удара.
  *AC:* техцентр не ставится, пока план не сменится; удар не стартует при
  < 6 planes одного типа (существующий гейт волны).
- **R5. Consumption NAVAL_PUSH.** rank 1 → sub pen + техцентр; производство
  VESSEL_MISSILESUB; dock-фаза разрешена даже при `ground_only` со старта.
  *AC:* при water-карте и доступной подлодке sub pen строится после радара;
  при недоступной подлодке R2 запрещает выбор, гейт не включается.
- **R6. Неблокирующая асинхронность.** Гейм-поток не ждёт HTTP; при занятом
  LM Studio — retry 5s ×3, затем отказ без падения и без stalls билд-ордера.
  *AC:* крашлоги/`aiboost-crash.log` пусты; ИИ продолжает строить по
  дефолтной цепочке после отказа.
- **R7. Регрессия.** One-shot useNavy и периодический стратег не изменены;
  существующие логи/директивы работают как раньше.
  *AC:* сравнение логов skirmish до/после: useNavy и directive-строки
  присутствуют и не дублируются.
- **R8. Сборка и деплой.** MSBuild Release|Win32 успешен; DLL задеплоена в
  папку мода и сверена (навык build-deploy-mod).
  *AC:* `RedAlert.dll` в `WorkshopContent\AIBoost\Data` и
  `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data` — одинаковые
  размер/время; игра стартует.

## 6. Задачи (для агента)

1. [x] [R2] Расширить `StratBuildStateJson`: availability-флаги
   (`can_build_tanya/mig/missile_sub/cruiser`), `navy_decision`, разбивка
   обороны врага (`aa_sites`, `tesla_count`, `flame_turret_count`,
   `rocket_infantry_count`). Реализовано в `StratBuildStateJson` +
   `StratEnemyStats` + `StratComputeEnemyStats`.
2. [x] [R1,R6] В `LLMStrategist.cpp`: промпт плана
   (`StratRadarPlanSystemPrompt`), one-shot worker
   (`StratRadarPlanThreadProc`, retry 5s ×3), парсер с валидацией
   allowed-set и демерджем (`StratParseRadarPlan`: reject NAVAL_PUSH без
   missile sub, дубликаты/unknown дроп, дефолт-добор MIG_SQUAD, ранги
   1..N без пропусков), атомики плана (`g_RadarPlanRanks/Active/MatchId`),
   запросы `RequestRadarTacticPlan/RadarPlanRequested/RadarPlanActive/
   RadarPlanRank`, сброс в `NewMatch`, join потока в `Shutdown`,
   логирование (action + llm log).
3. [x] [R1] Триггер в `HouseClass::AI()` (HOUSE.CPP ~:995): советская
   фракция, `BQuantity[STRUCT_RADAR] >= 1`, one-shot через мас houses;
   Allied → лог «skipped: allies, phase 2»; rush-доктрины 3/4/5 → лог
   «skipped: rush doctrine» (защита R0.4).
4. [x] [R3,R4,R5] Consumption в HOUSE.CPP: план-override в стратегической
   цепочке (после default dynamic strategy, с пересчётом `want_air`),
   `LLMDemandsDock` расширен rank-1 NAVAL_PUSH (soviet-only),
   блок кораблей `AI_Pick_Vessel` → VESSEL_MISSILESUB (fallback VESSEL_CA)
   при rank-1 NAVAL_PUSH; `LLMStrategist_WantsTanyaDrop` → true при
   rank-1 TANYA_DROP; `LLMStrategist_AirWingExpansionAllowed` → true при
   rank-1 MIG_SQUAD (soviet-only). Все точки consumption гейтятся
   советской фракцией (план — советская тактика).
5. [x] [R8] Сборка MSBuild Release|Win32 успешна (10:39), DLL задеплоена
   в `Mods\Red_Alert\AIBoost2\Data`, размер/время сверены
   (1 494 016 байт, 24/12/2026 10:39:40).
6. [x] [R0.7, фаза 0d] Корень «нет refinery после барака» найден по логу
   24.12 10:54: фазовая функция считала для СССР только STRUCT_TENT, а ИИ
   строит STRUCT_BARRACKS (TENT — 0 событий за все матчи) → фаза 2 вечна,
   фазы 3+ заблокированы. Исправлено: подсчёт обеих казарм в
   `AI_Build_Order_Phase` и `AI_BuildOrderBlocked`; добавлен денежный резерв
   `AI_EconomyReserve()` (refinery + war factory) с полом в `AI_Infantry` и
   `AI_Unit`. См. секцию 0.6.
7. [ ] [R1–R7] Тест: skirmish СССР vs ИИ (harNESS `auto_skirmish.py` или
   вручную), проверка `aiboost-llm.log` / `aiboost-action.log` по AC всех
   требований; отдельный прогон без Aftermath-контента (проверка R2/R5
   fallback).
8. [x] [R0.8, фаза 0e] Спам танков после war factory: вторая factory — фаза 5
   (сразу после первой), URGENCY_CRITICAL; dock/вторая руда/repair bay сдвинуты
   на фазы 6/7/8; naval-chain гейты `== 5` → `== 6`. Корень B5: repair bay
   (URGENCY_HIGH, но позже в списке BuildChoice) вечно держал фазу 7 и блокировал
   фазу 8; вторая factory имела URGENCY_MEDIUM и проигрывала HIGH-обороне.
   См. секцию 0.7. Сборка/деплой — повторный прогон задачи 5.

### Замечания по реализации (отклонения/уточнения к дизайн-секциям)

- **Фазa 6 и NAVAL_PUSH:** план приходит только после `AI_Build_Order_Phase()
  >= DONE` (радар гейтится фазой DONE), поэтому фаза 6 (dock) уже «в прошлом» —
  `AI_BuildOrderBlocked(SUB_PEN)` не блокирует (phase=DONE > stPhase=6),
  изменения в `AI_Build_Order_Phase` не потребовалось. Цепочка power-plant'ов
  к воде (гейт `phase == 6`, фаза 0e) при NAVAL_PUSH-после-DONE не идёт —
  работают direct dock-spot scan + MCV fallback (достаточно для water-карт).
- **Rush-доктрины:** запрос плана пропускается для `AIPersonalStrategyMode
  3/4/5` (они «владеют своим порядком») — усиление R0.4 сверх дизайна.
- **Faction-гейт consumption:** все точки внедрения в HOUSE.CPP и
  `AirWingExpansionAllowed` дополнительно проверяют советскую фракцию дома —
  план не должен открывать Allied-расширения в смешанных матчах.
- **`want_air` пересчёт:** план-override меняет `want_tech/want_air_combat/
  want_transport`, поэтому после него пересчитывается `want_air` (иначе
  MIG_SQUAD с `want_tech=false` не проходил бы гейт `if (want_tech || want_air)`).

## 7. Риски

- LM Studio недоступен/медленный → retry-путь и дефолтная цепочка (R6).
- `Can_Build(VESSEL_MISSILESUB)` зависит от rules INI (Aftermath) — проверять
  на момент запроса и дублировать в парсере; при сомнениях NAVAL_PUSH вниз
  ранга.
- Конфликт плана и директивы → задокументированный приоритет (план = стройка).
- Semantics `BQuantity` (счётчик включает недострой) — проверить по логу
  триггера на первом же тестовом прогоне.
- Флэп плана исключён by design (one-shot, без refresh).

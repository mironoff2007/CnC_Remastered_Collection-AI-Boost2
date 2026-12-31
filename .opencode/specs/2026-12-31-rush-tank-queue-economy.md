# SPEC 2026-12-31-rush-tank-queue-economy — очередь танков без остановки и без банкротства при раше

## Статус: complete

## User
Матч 31.12.2026 18:04–18:09 (AIBoost2, карта 48x48, bot=house 13 USSR vs player=house 12):
бот построил цепочку 4×PROC + APWR + FIX + MCV, обнулил кассу (credits 10000 → 9) и
выпустил лишь 3–4 танка за 4.5 минуты против 12 юнитов игрока (2 вар-завода).
Требования:
1. «после установки завода должна быть очередь танков без остановки» — очередь танков
   в вар-заводе не должна простаивать.
2. «бот должен на равне со мной танки делать, а то и быстрее» — темп танков >= темпа игрока.
3. Не строить APWR, когда достаточно простого POWR.
4. Не строить FIX в этом раш-контексте (пока касса нужна танкам).
5. Строительный спам не должен выпивать кассу раньше, чем потечёт танковый поток.

## Анализ матча (aiboost-action.log, session 18:04:57–18:09:11, T35048)
- Строительный порядок: POWR→BARR→PROC→WEAP→PROC→APWR→PROC→FIX→MCV→PROC.
- Credits: 10000 → 4500 (18:05:59) → 1745 (после APWR) → 475 → 31 → 9 (sto 18:06:48–18:07:33).
- `Available_Money()` = Tiberium + Credits; trace-строка `AI_Building` печатает только
  `Credits` — «credits=9» не означает отсутствие дохода: на 18:07:08 было 640 Tiberium + 9.
- Гейты зданий `(Cost_Of() < money || hasincome)` (HOUSE.CPP:8256 и ~40 других) разрешают
  ставить здания «под обещание дохода» — FIX/MCV/3-4-й PROC встали в очередь при credits=9.
- Танковая доктрина (HOUSE.CPP:9421) держит очередь завода при `Available_Money() < mainCost`
  («копим на танк») — но здания 계속 ели кассу, накопление не завершалось.
- MCV (HOUSE.CPP:9253-9280) не имеет денежного гейта вовсе; `aibChainMCV` (26.12) требует FIX
  и строгий порядок фаз 7→8→9→10 (PROC#3 → FIX → MCV → PROC#4 → WEAP#2) сам ведёт к цепочке.
- APWR: HOUSE.CPP:7735 `canAdvanced && factoryUp && Drain != 0` — приоритет APWR над POWR
  сразу после первого завода при любом brownout; простой POWR (300, +100) покрывал разрыв,
  а взялся APWR.
- Игрок уничтожил оба… нет — один завод бота (3× `Detach_All: house 13 lost factory`),
  перестройка WEAP==0 — CRITICAL, это не чинилось.
- Гипотеза «кап юнитов AIMaxTanksNr» — ОТВЕРГНУТА: в задеплоенном INI `AIMaxTanksBasic=500`
  (RULES.CPP default 75 тоже >> 23 юнитов матча). Кап не срабатывал.
- Mode 6 (TANK_RUSH limits) недостижим: INI пинит `AIStrategyMode=1`, а
  `AI_StrategySwitcher` (HOUSE.CPP:14224) форсит `AIPersonalStrategyMode = Rule.AIStrategyMode`.
  Поэтому все фиксы ключуются на `LLMStrategist_GroundRushActive()` (директива TANK_RUSH /
  TANYA_GROUND / HUNT_HARVESTERS или отсутствие первой директивы при AIUseLLM), не на номер мода.

## Дизайн
### Fix 1 (ядро) — денежный резерв танкового раша
Новый метод `HouseClass::AI_TankRushReserve()` (HOUSE.H/HOUSE.CPP):
возвращает цену основного танка (та же CostBias-оценка, что у доктрины AI_Unit),
умноженную на `Rule.AITankRushReservePercent` / 100. Возвращает 0, когда:
human / campaign (GAME_NORMAL) / mode 5 (пехотный раш) / `!LLMStrategist_GroundRushActive()`
/ нет основного танка / percent <= 0 (knob off).

AI_Building (блок выбора BuildChoice): не-критические здания могут выбираться только из
surplus'а над резервом — `money - cost >= reserve`:
- generic CRITICAL picker (стратегические цели/pads): фильтр + hold (ConYard idle этот тик);
  именованные CRITICAL (economy floor / brownout / silo / WEAP) освобождены — это инвестиции;
- HIGH branch: если выбранный tie-breaker'ом здание не проходит — рескан первого
  подходящего HIGH; если нет — hold (не строить этот тик);
- MEDIUM/LOW reservoir sampling: неподходящие записи пропускаются.
- STRUCT_WEAP освобождён всегда: завод = пропускная способность танков (решение ниже).
Статический хелпер `AI_RushCashEligible(money, reserve, st)` над AI_Building.
Троттлинг-лог `AI_Building tank-reserve hold` (5s) для верификации в action.log.

### Fix 2 — POWR вместо APWR при малом разрыве
HOUSE.CPP:7735: APWR только если `Drain - AIPotentialPower > 100` (простая электростанция
+100 не закрывает разрыв) ИЛИ POWR не строится; иначе дешёвый POWR. Слот 26.12
(«после первого завода, по необходимости») сохранён для больших разрывов; last-resort
ветка не тронута.

### Fix 3 — MCV только из surplus'а
AI_Unit MCV-блок: `aibMcvCashOk = reserve <= 0 || Available_Money() >= MCV_cost*CostBias + reserve`.
- `aibChainMCV` (26.12) получает `&& aibMcvCashOk`;
- 33%-ветка: `(HaveNoConYardAndNoMCV || (aibMcvCashOk && Percent_Chance(33)))` —
  восстановление базы (нет ConYard и нет MCV) освобождено;
- naval MCV (AINavalBuildMCV) не тронут — отдельная доктрина.

### Fix 4 — пехота не ест танковый резерв
AI_Infantry generic-блок (10210/10215, обе #ifdef-ветки): защитные триггеры
(паритет с вражеской пехотой, airthreat E3) remain бесплатными; ветки
`money > InfantryReserve` и квота `CurInfantry < CurBuildings*mult` дополнительно требуют
`Available_Money() >= cost + reserve`. Mode 5 (wave-quota) не тронут (reserve=0 для mode 5).

### Fix 0 — ОТВЕРГНУТ: кап юнитов
`AIMaxTanksNr` в конфиге пользователя = 500 — кап не был причиной. Не трогаем (минимальный диф).

### decisions
- Резерв = 100% цены основного танка (не доля): жёстче всего выполняет «очередь танков без
  остановки»; buildings-strangling приемлем, потому что CRITICAL-исключения (economy floor
  PROC#1-#2, brownout power, silo, WEAP) сохраняют доход, а WEAP-исключение строит заводы.
  Кнопка `AITankRushReservePercent` (default 100, 0=off) — путь отката.
- WEAP освобождён из резерва: второй завод конвертирует кассу в танковый поток напрямую
  («на равне со мной» — у игрока было 2 завода); bankruptcy-риск перекрыт тем, что заводы
  не являются мёртвым грузом (в отличие от FIX/APWR/PROC-superfluous).
- Ключ — `LLMStrategist_GroundRushActive()`, не номер мода: mode 6 недостижим при пиненном
  INI (см. анализ). GroundRushActive=true и до первой директивы (default-доктрина) и во время
  TANK_RUSH/TANYA_GROUND/HUNT_HARVESTERS; false на островах и при air/drop директивах.
- FIX не блокируется полностью (сохраняем цепочку 26.12 FIX→MCV), а переводится на surplus:
  строится только когда касса позволяет и танкам, и FIX.
- HouseClass layout frozen — только метод + локальные переменные, новых полей нет.

### Фикс-ап 31.12 (фидбек юзера после первого деплоя): отсрочка FIX→MCV
Юзер: «потерянный MCV / отсутствие ConYard восстанавливаются бесплатно — не надо,
надо как у игрока; просто это FIX→MCV надо отложить немного после накопления
танков, а на слишком маленьких картах можно и не делать».

Изменения относительно первой итерации:
- **Убрана «бесплатная» ветка восстановления MCV** (`HaveNoConYardAndNoMCV`):
  теперь ВСЕ ветки MCV требуют `aibMcvCashOk` (деньги сверх резерва) — как у
  игрока: перестройка платная. Ветка пропускает только tank-count/small-map гейт.
- **Новый хелпер `AI_ExpansionChainAllowed()`** (HOUSE.H/HOUSE.CPP): вне раш-
  системы (human/campaign/mode 5/нет ground-rush директивы) — всегда true (старое
  поведение); под наземным рашем — false на маленьких картах (`LLMStrategist_IsSmallMap()`,
  новый экспорт обёртка над static `StratIsSmallMap`, кэш на матч) и пока
  `combatTanks < Rule.AITankRushMinTanksBeforeExpansion` (сумма LTANK+MTANK+MTANK2+HTANK,
  тот же прецедент 3 танков, что и у гейта второго WEAP в AI_BuildOrderBlocked).
- **Очередь FIX (блок repair bay, ~8312)**: `&& AI_ExpansionChainAllowed()`.
- **Фаза 8 build order (~12417)**: то же условие — фаза ПРОПУСКАЕТСЯ пока цепочка
  отложена, поэтому фазы 9/10 (PROC#4, WEAP#2) не заложники отложенной цепочки;
  когда танки накопились, фаза 8 возобновляется и цепочка идёт в исходном порядке
  26.12 (FIX → MCV → PROC#4 → WEAP#2). На малых картах фаза 8 не активна никогда.
- **MCV-блок AI_Unit (~9410)**: `aibChainMCV` и 33%-ветка дополнительно требуют
  `aibExpansionOk`; recovery-ветка — только деньги.
- **Новая кнопка `AITankRushMinTanksBeforeExpansion`** (default 3, [MOREQOL],
  RULES.H/CPP + AIBOOST.INI): 0 = без tank-гейта (только денежный).
- Таблицы STRUCT_REPAIR в AI_Raise_Power/AI_Raise_Money (7280/7355) — очереди на
  ПРОДАЖУ, не тронуты. `AI_BUILD_ORDER_DONE = 11`: второй FIX (stPhase=DONE)
  фазово открыт после завершения цепочки, но проходит через новый гейт.

## Tasks
- [x] T1. SPEC создан.
- [x] T2. RULES.H/RULES.CPP: `AITankRushReservePercent` (default 100, [MOREQOL]).
- [x] T3. HOUSE.H: объявление `AI_TankRushReserve()`; HOUSE.CPP: определение.
- [x] T4. HOUSE.CPP: `AI_RushCashEligible` + фильтры выбора в AI_Building (CRITICAL generic /
      HIGH / MEDIUM-LOW) + троттлинг-лог.
- [x] T5. HOUSE.CPP: Fix 2 (POWR vs APWR, строка ~7735).
- [x] T6. HOUSE.CPP: Fix 3 (MCV cash gate, ~9253-9280).
- [x] T7. HOUSE.CPP: Fix 4 (infantry surplus gate, ~10204-10219).
- [x] T8. AIBOOST.INI (repo template): AITankRushReservePercent=100 + комментарий.
- [x] T9. Build Release|Win32 (0 errors).
- [x] T10. Deploy DLL + INI в папку мода, сверить размеры/время.
- [x] T11. Commit (SPEC-ID).
- [x] T12. Фикс-ап: экспорт `LLMStrategist_IsSmallMap()` (LLMStrategist.cpp/h).
- [x] T13. Фикс-ап: кнопка `AITankRushMinTanksBeforeExpansion` (RULES.H/CPP + INI).
- [x] T14. Фикс-ап: `AI_ExpansionChainAllowed()` (HOUSE.H/CPP) + гейты FIX-очереди,
      фазы 8 и MCV-блока; убрана бесплатная recovery-ветка MCV.
- [x] T15. Фикс-ап: Build Release|Win32 + деплой DLL/INI.
- [x] T16. Фикс-ап: Commit + push.

## Verification
- Компиляция Release|Win32 без ошибок.
- Логическая сверка: все новые условия короткозамкнуты на `reserve > 0` / GroundRushActive —
  поведение не-раш матчей (air/drop директивы, острова, campaign, mode 3/4/5, без LLM)
  не меняется.
- После деплоя: следующий матч — в action.log искать `AI_Building tank-reserve hold`,
  отсутствие APWR при малом разрыве, непрерывный поток `AI_Unit tank doctrine` строк.
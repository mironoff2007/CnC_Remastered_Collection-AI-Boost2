# SPEC: Strategy pipeline —opening (tank rush default / dice infantry rush) → midgame (algorithmic Tanya drop) → late game (air wing + superweapons)

**Дата:** 2027-01-01
**Статус:** внедрено (сборка 01.01.2027, RedAlert.dll + INI задеплоены; ожидает проверки в матче)
**Ветка:** lmstudio

## 1. Требование пользователя (цитаты 31.12–01.01)

1. «всегда танковый раш стратегия» — дефолт для всех ИИ-домов.
2. «если базы близко, то с вероятностью раш пехотой» — детерминированный бросок (не LLM), уже существует.
3. «флот по решению ллм пока» — useNavy-анализ LLM, уже существует.
4. «дроп тани по воздуху или по земле по алгоритмам расстояния и наличия дотов вышек огненных» — **чисто алгоритм, без LLM** (решение пользователя 01.01). Триггер из предыдущего сообщения: «после установки 2ого военного завода и радара».
5. «лейтгейм 6++ мигов и 6+ логбоу» — крыло авиации открывается и пополняется.
6. «супероружие в лейтгейме» — ядерка/хроносфера/железный занавес.
+ «казарма есть всегда, в танковом раше пехота саппортит базу и раш без нагрузки на экономику» — дефолт = режим 1 (динамик с фазовым ордером power→казарма→refinery→WF), НЕ жёсткий режим 6 (там AIBarracksLimit=0).
+ «tank fallback как сейчас + разблокировка по триггеру» — режим 5 (пехотный раш) снимается после tank fallback + радара.
+ «ЛЛМ нужна чтобы принять решение о смене стратегии» — LLM остаётся chooser'ом宏观-стратегий; дроп — исключение, purely algorithmic.

## 2. Что найдено в коде (обоснование)

- `AI_StrategySwitcher` (HOUSE.CPP ~14436): при `AIStrategyMode==0` режим = `Random_Pick(1,7)` — жребий, а не «танковый раш по умолчанию». Противоречит п.1.
- Режим 6 (HOUSE.CPP 14125): `AIBarracksLimit=0` — против «казарма есть всегда».
- Режимы 3–7 — пожизненные капы без разблока; `LLMStrategist_AirWingExpansionAllowed` (LLMStrategist.cpp 3191) возвращает false для 3/5/6/7 и блокируется `GroundRushActive()` под любой граунд-директивой → авиация/дропы в лейтгейме невозможны, пока LLM выбирает TANK_RUSH (а в логах 31.12 он выбирал только его).
- Механизм крыла 6+ МиГ/Longbow уже есть (`AI_Aircraft` 10616–10631: waveSize≥6, needMig/needLb replenish) — нужен только open гейта.
- `StratTanyaDropJustified` (LLMStrategist.cpp 8649): one-shot скан карты (вода≥8% ИЛИ площадь≥96×96 ИЛИ острова) — решает «Chinook-дроп vs Тanya pe(shcom)». Новый алгоритм пользователя (дистанция+доты, триггер 2-й WF+радар) заменяет его ПОСЛЕ триггера; до триггера старая логика сохраняется (острова/большие карты не регрессировать).
- `AIB_TankFallback` (HOUSE.CPP 1028): волны пехоты → WF=1, 30 танков внутри режима 5. SPEC 2027-01-01 (user: «сократи до 2х волн, потом танковый раш»): `AIB_TANK_FALLBACK_WAVES` 3 → 2.
- Супероружие: динамические режимы 1/2 не обнуляют `AINukeLimit`/`AIIronCurtainLimit`/`AIChronosphereLimit` — vanilla+mod очередь (HOUSE.CPP 8069/8080/8559/8576) уже строит их в динамике; жёсткие режимы 3–7 обнуляют. Значит п.6 закрывается режимом 1 по умолчанию + разблокировкой режима 5.
- `LLMStrategist_HouseTick` вызывается только под `Rule.AIUseLLM` (HOUSE.CPP 1074) — алгоритм дропа должен жить отдельно (вызов рядом с `AI_UpdateLLMRushAnalysis`, вне LLM-гейта).

## 3. Реализация

### 3.1 Дефолт = режим 1 (HOUSE.CPP, AI_StrategySwitcher)
- Обе ветки `Random_Pick(1, 7)` → `AIPersonalStrategyMode = 1` (первичный выбор и naval-war re-roll).
- Комментарий-шкала 0–7 обновлён: 0 = «не задан → дефолт 1 (tank-rush opening через LLM-директиву TANK_RUSH), рандома больше нет».

### 3.2 Разблокировка режима 5 (HOUSE.CPP, AI_CalcDynamics)
- Перед блоками капов режимов: `mode==5 && LLMStrategy_RushApplied(ID) && AIB_TankFallback(this) && BQuantity[STRUCT_RADAR] > 0` → `AIPersonalStrategyMode = 1` + одноразовый лог (новая маска `aibRushReleased[HOUSE_COUNT]` рядом с `aibRushWavesSent`).
- После разблока дом = полная динамика: 2-й WF, авиация по гейтам, супероружие, LLM-стратегии.

### 3.3 Алгоритм дропа (LLMStrategist.cpp) — чисто детерминированный
- Новое состояние: `g_DropAdvice[HOUSE_COUNT]` (-1 нет/не вычислено, 0 GROUND, 1 AIR) + `g_DropAdviceMatch[]` + `g_DropAdviceTick[]` (троттл 5 с на дом).
- `LLMStrategist_UpdateDropAdvice(house)` — вызывается из HOUSE.CPP вне AIUseLLM-гейта:
  - триггер: `QuantityB(STRUCT_WEAP) >= 2 && QuantityB(STRUCT_RADAR) >= 1`, иначе advice = -1;
  - `LLMStrategist_BasesWaterSeparated(house)` → AIR (самое сильное обоснование, как 26.12);
  - иначе: Chebyshev-дистанция баз (`LLMStrategist_FindBaseCell`) и счётчик оборонительных зданий врага `QuantityB(PILLBOX+TURRET+FLAME_TURRET+TESLA)` у его базы:
    `AIR = (dist > Rule.AIDropAirMaxDist) || (defenses >= Rule.AIDropAirMinDefenses)`, иначе GROUND;
  - лог при смене решения.
- Экспорты: `LLMStrategist_DropAdvice(house)`, `LLMStrategist_DropAdviceAir(house)`, `LLMStrategist_DropAdviceGround(house)`; сброс в `LLMStrategist_NewMatch`.
- `StratTanyaDropJustified`: advice ≥ 0 → `return advice == AIR`; иначе старая one-shot-скан-логика (big/water/island).
- Новые RULES-ключи (STRATEGY_SETTINGS.INI [StrategySettings], ProcessStrategySettings + RULES.H + дамп-лог):
  - `AIDropAirMaxDist` (default 30) — дальше этой дистанции наземная доставка нереалистична → AIR;
  - `AIDropAirMinDefenses` (default 2) — сток/турель/огневая башня/тесла врага ≥ этого → AIR.

### 3.4 Производство под алгоритм (HOUSE.CPP)
- Chinook-standing gate (10676): `|| LLMStrategist_DropAdviceAir(this)` — Chinook строится даже под TANK_RUSH-директивой, когда алгоритм решил AIR.
- Tanya gate (10497): break только если `GroundRushActive && !TANYA_GROUND && LLMStrategist_DropAdvice(this) < 0` — advice GROUND/AIR разрешает производство Тани (GROUND — идёт пешком с волной через StratOrderTanyaWalk, AIR — груз Chinook).
- Вес Тани (10510): `DropAdviceAir` добавляется к условию 18.
- Engineers gate (10483): `DropAdviceAir` снимает блокировку (захват целей дропом).

### 3.5 Лейтгейм-авиация (LLMStrategist.cpp, AirWingExpansionAllowed)
- После блока жёстких режимов: триггер (`STRUCT_WEAP >= 2 && STRUCT_RADAR >= 1`) → пропустить `GroundRushActive`-блок и перейти к эконом-гейтам (экономика здорова, ≥2 refineries, ≥2 WF, ≥10 танков, армия ≥ врага). Крыло (аэродром/вертолётки + пополнение до waveSize≥6) открывается в лейтгейме даже под граунд-доктриной.
- Режимы 3/5/6/7 по-прежнему блокируют (пин/доктрина), но режим 5 разблокируется п.3.2, а дефолт теперь 1.

### 3.6 Промпт LLM (LLMStrategist.cpp, system prompt)
- Одна строка LATE GAME: после 2-го WF+радара крыло 6+ МиГ/Longbow поддерживается автоматически, супероружие доступно (СССР: Nuke+Iron Curtain; альянс: Chronosphere) — CHRONOSPHERE/AIR_STRIKE/TANYA_DROP остаются валидным выбором.

### 3.7 INI
- `WorkshopContent\AIBoost\CCDATA\STRATEGY_SETTINGS.INI`: +`AIDropAirMaxDist=30`, +`AIDropAirMinDefenses=2` с комментариями (цитаты пользователя).
- `AIBOOST.INI`: `AIStrategyMode=0` уже выставлен (пин выключен — ИИ решает сам).

### 3.8 Фиксы по матчу 01.01 01:39 (дом 13, СССР, water-separated)

- **F1 — советский капа вертолётных площадок**: «союзный» гейт HPAD (HOUSE.CPP ~8427) не имел проверки фракции → СССР настрогал 4 площадки (кап AIHelipadAlliedLimit ≥ 3). Добавлен `aibAlliedPadGate` (не USSR/UKRAINE/BAD); у СССР остаётся только гейт с капой 1 (:8462).
- **F2 — Chinook ждёт техцентр**: цепочка дропа radar → tech → helipad → Chinook; в матче 01:39 Chinook построили за 4 минуты ДО начала техцентра, и он стоял без груза. В Chinook-гейт (~10704) добавлено требование фракционного техцентра (исключение — техцентр build-banned).
- **F3 — Таня под дроп**: (a) вес Тани 18 → 30, когда advice=AIR + Chinook в строю + Тани < 2 (в матче 10 инженеров и 1 Таня за 16 с до конца матча); (b) в AI_Vessel (~9817) флот не строится, пока advice=AIR + Chinook есть + Тани < 2 + казарма жива (в матче 7 LST + 10 субмарин сожрали экономику).

## 4. Решения

- **D1:** Дефолт — режим 1 (динамик + фазовый ордер + LLM TANK_RUSH), а не жёсткий режим 6: «казарма есть всегда, пехота саппортит, без нагрузки на экономику».
- **D2:** Дроп — purely algorithmic (выбор пользователя), LLM только宏观-стратегии (navy/air strike/defend/chrono и т.п.).
- **D3:** До мидгейм-триггера `StratTanyaDropJustified` работает по-старому (острова/большие карты) — нет регресса 25.12/26.12.
- **D4:** Авиация в лейтгейме открывается триггером, но эконом-гейты (2 refineries, 10+ танков, армия ≥ врага) остаются — защита от bankruptcy-сценария 26.12 (42 Longbow).
- **D5:** Супероружие без нового кода: режим 1 по умолчанию + разблокировка 5 возвращают динамические лимиты (AINukeLimit и т.д.), очередь строек vanilla/mod уже есть.
- **D6:** Algoritm дропа живёт вне `Rule.AIUseLLM` (вызов в HOUSE.CPP рядом с rush-анализом) — «без LLM» в буквальном смысле.

## 5. Деплой и проверка

- Сборка Release|Win32 (skill build-deploy-mod), деплой RedAlert.dll+pdb+CCDATA (AIBOOST.INI + STRATEGY_SETTINGS.INI).
- Ожидание в action-логе следующего матча:
  - `AI_StrategySwitcher: house=N, strategy changed 0 -> 1 (DEFAULT), ini_forced=0`;
  - `DropAdvice: house=N match=M trigger=WF2+RADAR dist=X defenses=Y -> AIR/GROUND`;
  - при режиме 5: `infantry rush RELEASED (tank fallback + radar) -> mode 1`;
  - в лейтгейме: pads/airstrip строятся, крыло ≥6, супероружие в очереди.

## 3.9 Фиксы матча 11:00–11:17 (01.01.2027, дом 13 СССР vs 12)

Жалобы пользователя: «4 завода при слабой экономике, в таню не пошёл, в миги тоже».

**Диагноз (один корень на все три):**
- Директива `TANK_RUSH` не снималась весь матч (flip suppressed по 90 s hold) → `LLMStrategist_GroundRushActive()=true` → standing-гейт (HOUSE.CPP ~8762) и dynamic-гейт режима 1/2 (~8770) не ставили `want_tech/want_air` → **радар не строился ни разу** (`strategic target` = 0 строк, `DropAdvice` = 0 строк).
- Триггер дропа (WF2+RADAR) и late-game триггер авиакрыла (`WEAP>=2 && RADAR>=1`) требуют радар → мёртвая петля: нет радара → нет триггера → нет радара. Итог: ни Тани, ни MiG, `AirStrike hold: mig=0 need 6` весь матч.
- 4 WEAP: ветка naval/mixed `AIWarFactoryLimit = AIWarFactoryLimitNaval(2) × IncreaseLimit(2) = 4`; очередь строила заводы по `hasincome`, пока 49 запусков SS (14 банов placement aborted) выкачивали кошелёк → к 11:13 ИИ продавал свои здания (`AI_Raise_Money: selling FTUR/Tesla/SubPen`).

**Правки (HOUSE.CPP):**
1. **Разблокировка цепочки под ground rush после 2-го завода** (~8762/8770): `groundRushBlocking = GroundRushActive() && WEAP < 2`. Как только армия расширилась до 2-го WEAP, standing+dynamic гейты открывают radar → tech → helipad/airstrip параллельно с танковым натиском. Экон-гейты авиакрыла (D4) и legacy-гейт дропа (D3) не тронуты.
2. **Экон-гейт 2-го+ завода** (~8110): первый завод — как раньше (`money > cost || hasincome`), второй и далее требуют реальных кредитов `money >= cost + 2000` (буфер). Останавливает очередь 4 заводов в умирающей экономике.
3. **Эскалация бана юнитов/судов при повторных провалах размещения** (`Note_Vessel_Production_Failed`): счётчик больше не сбрасывается; каждый новый порог удваивает бан (90 s → 180 → 270 → 360 s, кап 4x). Плоские 90 s просто перезапускали retry-цикл SS-спама.

**Проверка в следующем матче (action-лог):**
- после 2-го WEAP: `AI_Building strategic target: house=N type=17(RADAR)` → затем STEK(19)/HPAD(14);
- `DropAdvice: ... trigger=WF2+RADAR` появляется (в матче 11:00 было 0 строк);
- WEAP №3–4 не строятся при кредитах < 4000;
- баны SS растут: `banned for 180000 ms` и т.д.

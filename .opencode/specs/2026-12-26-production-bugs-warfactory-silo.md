# SPEC: Три бага производства — варфактори только танки, «ore factory» вместо ore truck, отложенные silo

- **Status:** IMPLEMENTED (26.12.2026) — код написан, DLL собрана и задеплоена; эмпирическая проверка в игре (сквармиш-матч) — следующий шаг
- **Date:** 2026-12-26
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)
- **Источник:** репорт пользователя по матчу 26.12 22:11 (house=13, Allies, LLM-стратег);
  логи `F:\SteamLibrary\steamapps\common\CnCRemastered\aiboost-action.log`.

---

## 1. Баги (дословно от пользователя)

1. «в варфактори строит ore track, очередь не надо им забивать, только танки, средний танк»
2. «вместо оре трака надо ставить ор фактори»
3. «вечно строит ore silo и забивает очередь строительства, пусть на пару ходов его
   откладывает, ставит несколько штук, потом пауза на 3 здания, если это не механизм
   дорожки к воде для дока, тогда после установления дока надо сбросить требовние
   строит silo и снова откаладывать silo на 3 других здания»

## 2. Диагностика (по логам + коду)

- **Баг 1/2:** `AI_Unit` (HOUSE.CPP) ставил `BuildUnit = UNIT_HARVESTER`, когда
  `UQuantity[UNIT_HARVESTER] < AI_Economy_HarvesterQuota()` (квота `max(2*PROC, PROC+1, 2)`).
  HARV в rules.ini имеет `Prerequisite=weap,proc` — значит строится **на варфактори**, и
  экономическая очередь забивала его ore truck'ами вместо танков (лог:
  `Production_Begun: UNIT=HARV(id=7)` 22:11:3 вперемешку с 1TNK).
- **Баг 3:** правило «Build Silo if storage above x %» (`Tiberium > Capacity*0.99` →
  STRUCT_STORAGE, URGENCY_CRITICAL) всегда активно: после окончания naval-цепочки
  (лог 22:11:55 «naval chain stopped..., silos_used=3») SILO-строительство продолжилось
  до 22:16:01 — постоянный спрос от правила хранилища, а не от цепочки.

## 3. Решения

- **«ор фактори» (баг 2) = рекорф (STRUCT_REFINERY / PROC).** Отдельного здания
  «ore factory» в RA нет; смысловая пара «вместо ore truck — ore factory» = доход
  через линию рекорфов, а не через очередь грузовиков на варфактори. Каждый
  завершённый рекорф бесплатно выдаёт ровно один harvester
  (`BuildingClass::Grand_Opening`, BUILDING.CPP). Если пользователь имел в виду
  другое — правки локализованы и легко корректируются.
- **«средний танк» (баг 1) = приоритет UNIT_MTANK2 (2TNK)** в `AI_MainTankType`:
  союзники — 2TNK (medium) → 3TNK → 1TNK (фолбэк); СССР — 3TNK (heavy, среднего
  танка у СССР нет) → 2TNK → 1TNK. Очерёдность через `Can_Build(..., ActLike)` +
  `Control.TechLevel` (2TNK TechLevel=6, в сквармише доступен).
- **Отложенные silo (баг 3):** пакетная машина состояний, а не таймер — «пауза на
  3 здания» считается по началам производства ДРУГИХ зданий (как просил
  пользователь), без часов.

## 4. Реализация (26.12.2026)

### 4.1 Варфактори — только танки (баг 1)

- HOUSE.CPP `AI_Unit`: блок постановки `BuildUnit = UNIT_HARVESTER` закомментирован
  (оставлен как историческая справка). Очередь варфактори = танковая доктрина
  (`AI_MainTankType`, вызовы ~8819/9291) + MCV/хроно-танки по своим правилам.
- `AI_MainTankType`: приоритет среднего танка (см. решения выше).
- Освобождение от tank cap (`CurUnits > AIMaxTanksNr`): старое условие
  «harvesters ниже квоты» заменено на «рекорфов ниже economy floor»
  (`AI_Economy_RefineryFloor`), т.к. harvesters больше не ставятся и старое
  условие было бы вечно истинным.

### 4.2 «Ore factory» вместо ore truck (баг 2)

- `AI_Economy_HarvesterQuota()` = число построенных рекорфов (min 1, cap
  `Rule.AIHarvesterMaxLimit`) — квота теперь отражает то, что линия рекорфов
  сама выдаёт free harvesters; кампанийная ветка `AIHarvesterMultiplier` убрана.
- Стоп-условие рекорфов в `AI_Building`: удалён тест паритета
  `HARV >= 2*PROC` (недостижим в новой доктрине); рекорфы строятся до
  `AIRefineryLimit` / пока есть руда (`IsTiberiumShort`).
- Единственный живой потребитель квоты: `aibHarvOk` в `AI_Aircraft` (гейт
  пополнения крыла Longbow/MiG/Chinook) — самовосстановление через новые
  рекорфы, пока PROC < лимита.

### 4.3 Отложенные silo (баг 3)

- HOUSE.H: поля `AISiloBatchCount`, `AISiloPauseBuildings` (рядом с naval-chain
  переменными). HOUSE.CPP: константы `g_AISiloBatchSize = 2`,
  `g_AISiloPauseBuildings = 3`.
- `Production_Begun` (RTTI_BUILDING, только `!IsHuman`):
  - silo (STRUCT_STORAGE) начал производство → `AISiloBatchCount++`; партия
    `g_AISiloBatchSize` заполнена → обнулить счётчик и взвести паузу
    (`AISiloPauseBuildings = 3`), лог «silo batch complete»;
  - док (STRUCT_SHIP_YARD / STRUCT_SUB_PEN) начал производство → сброс партии
    и повторная взводка паузы («после установления дока сбросить требовние и
    снова откладывать на 3 здания»), лог «dock begun - silo requirement reset»;
  - любое другое здание → `AISiloPauseBuildings--` (пауза истекает по другим
    зданиям, как просил пользователь).
- `AI_Building`: правило «Build Silo if storage above x %» подавляется, пока
  `AISiloPauseBuildings > 0`.
- **Naval-цепочка освобождена:** silo'ы цепочки к воде (блок «Keep the chain
  walking», фаза 5) не/Gate'ятся паузой — это механизм доступа к доку, а не
  спрос хранилища («если это не механизм дорожки к воде для дока»).

## 5. Проверка

- [x] MSBuild Release|Win32 — успешно (0 errors).
- [x] Деплой: `WorkshopContent\AIBoost\Data\RedAlert.dll` →
      `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\` — размер/время
      совпадают (DEPLOY OK, 26.12 23:00).
- [ ] В игре: следующий сквармиш-матч, проверить в `aiboost-action.log`:
      1. нет `Production_Begun: UNIT=HARV` с варфактори; очередь — танки
         (у союзников преимущественно 2TNK);
      2. рекорфы строятся линией (≥ economy floor), free harvesters приходят
         с каждым рекорфом;
      3. silo'ы идут партиями по 2, между партиями пауза ≥ 3 начала производства
         других зданий (логи «silo batch complete» / «dock begun - silo
         requirement reset»); naval-цепочка к доку silo'ы ставит как раньше.

## 6. Затронутые файлы

- `REDALERT/HOUSE.H` — поля отложенных silo.
- `REDALERT/HOUSE.CPP` — все три фикса (AI_Unit, AI_MainTankType,
  AI_Economy_HarvesterQuota, AI_Building, Production_Begun, константы).
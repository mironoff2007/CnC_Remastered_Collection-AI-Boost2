# SPEC: Тестовые флаги ИИ — отдельный AITESTFLAGS.INI (Tanya drop / вертолёты союзников / самолёты СССР)

- **Status:** IMPLEMENTED (28.12.2026) — код написан, DLL собрана (Release|Win32) и задеплоена; эмпирическая проверка в игре — следующий шаг
- **Date:** 2026-12-28
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель

Добавить три независимых тестовых переключателя ИИ в **отдельный** ini-файл
(`AITESTFLAGS.INI`, не AIBOOST.INI):

1. **DisableTanyaDrop** — выключить тактику сброса Таньи (Chinook + Tanya drop);
2. **DisableAlliedHelicopters** — выключить постройку вертолётов союзников (крыло Longbow);
3. **DisableSovietPlanes** — выключить постройку самолётов СССР (крыло MiG).

Флаги — для тестирования (A/B-сравнение поведения ИИ без этих механик).
**Отсутствие файла (или секции/ключа) ⇒ все функции включены** (текущее
поведение по умолчанию). Файл читается один раз при старте игры.

---

## 2. Дизайн

### 2.1 Загрузка конфига

- Новый глобальный `CCINIClass AITestFlagsINI` (`GLOBALS.CPP`, extern в `EXTERNS.H`).
- `INIT.CPP` (~332): после загрузки AIBOOST.INI —
  `AITestFlagsINI.Load(CCFileClass("AITESTFLAGS.INI"), false);` (опциональная
  загрузка, как AIBOOST.INI) + unconditional `Rule.LoadTestFlags(AITestFlagsINI);`.
- `RulesClass::LoadTestFlags` (`RULES.CPP`): если секция `[AITestFlags]`
  отсутствует — явно сбрасывает все три флага в false и логирует это
  (`AI_MOD_RULES`); иначе читает ключи через `Get_Bool(..., false)`.
  `Get_Bool` (`INI.CPP:1081`) принимает `true/false/yes/no/1/0` (первый символ).
- Члены `RulesClass` (`RULES.H`): `AITestDisableTanyaDrop`,
  `AITestDisableAlliedHelicopters`, `AITestDisableSovietPlanes` — все `false`
  по умолчанию (in-class initializers).

### 2.2 Файл `AITESTFLAGS.INI`

`WorkshopContent\AIBoost\CCDATA\AITESTFLAGS.INI` — шаблон с комментариями,
все ключи `=false`. Деплоится в папку мода (`...\AIBoost2\CCDATA\`).
Секция: `[AITestFlags]`, ключи: `DisableTanyaDrop`, `DisableAlliedHelicopters`,
`DisableSovietPlanes`.

### 2.3 Точки гейтирования (HOUSE.CPP / LLMStrategist.cpp)

Классификация авиации ИИ (`AI_Aircraft`, HOUSE.CPP): СССР строит только MiG
(вертолёт Hind — только как support-элемент дропа), союзники — только Longbow
(единственный вертолёт союзников); Chinook (TRANSPORT) — транспорт дропа;
Yak/Badger/U2 ИИ не строит никогда. Поэтому четыре ветки производства покрывают
всю авиацию ИИ.

**Производство (`HouseClass::AI_Aircraft`):**

| Ветка | Флаг |
|---|---|
| `BuildAircraft = AIRCRAFT_TRANSPORT` (Chinook) | DisableTanyaDrop |
| `BuildAircraft = AIRCRAFT_LONGBOW` (крыло союзников) | DisableAlliedHelicopters |
| `BuildAircraft = AIRCRAFT_HIND` (support дропа) | DisableTanyaDrop |
| `BuildAircraft = AIRCRAFT_MIG` (крыло СССР) | DisableSovietPlanes |

**Выполнение дропа (`StratApplyDirective`, LLMStrategist.cpp ~5905):**
`if (!Rule.AITestDisableTanyaDrop && StratTanyaDropJustified(house))` —
при выключенном флаге Танья деградирует к пешей атаке
(`StratOrderTanyaWalk`, уже существовавший fallback). Производство самой Таньи
не тронуто (она dual-role: сражается на земле и есть пехотинец).

**Инфраструктура (HOUSE.CPP `AI_Building`)** — площадки не должны строиться
для выключенной авиации (иначе ИИ пустит деньги на инфраструктуру и тест
загрязнится):

| Гейт | Флаг |
|---|---|
| ВПП generic-очередь (`airWingExpand`-экспансия) | DisableSovietPlanes |
| Allied helipad: terms `WantsAirCombat` / `WantsChinookTanya\|\|WantsTanyaDrop` / `BasesWaterSeparated` | DisableAlliedHelicopters / DisableTanyaDrop |
| Soviet support helipad (единый пэд под Chinook/Hind) | DisableTanyaDrop (весь блок) |
| Страт-цепочка: `want_transport → HELIPAD` | DisableTanyaDrop |
| Страт-цепочка: `want_air_combat && strat_soviet → AIRSTRIP` | DisableSovietPlanes |
| Страт-цепочка: `want_air_combat → HELIPAD` (SS=Hind, союзники=Longbow) | фракционно: SS→DisableTanyaDrop, союзники→DisableAlliedHelicopters |
| Доктрина площадок крыла: `wingStripTarget` / `wingPadTarget` | DisableSovietPlanes / DisableAlliedHelicopters |

**Parity-ремонт не тронут** (самолёты, размещённые на карте сценарием, всегда
получают посадочные площадки — это восстановление после потерь, не рост).

### 2.4 Решения

- **D1:** Флаги гейтят только ИИ (ручная постройка игроком не блокируется) —
  это AI-мод, тесты касаются поведения бота.
- **D2:** Функции `LLMStrategist_Wants*` не менялись — гейты стоят в точках
  потребления (производство/выполнение/инфраструктура). Меньше риск сломать
  планировщик; LLM-директива TANYA_DROP при выключенном флаге деградирует в
  пешую Танью + обычную тактику.
- **D3:** Отдельный файл (не секция в AIBOOST.INI) — по требованию пользователя;
  AIBOOST.INI может перезаписываться Steam Workshop, отдельный файл проще
  держать личным.
- **D4:** `LoadTestFlags` вызывается unconditional (даже если файл не загрузился)
  и явно сбрасывает дефолты — garanteed «нет файла ⇒ всё включено», плюс лотт
  в aiboost-action.log для отладки.

---

## 3. Verification

- [x] MSBuild Release|Win32 — success (`RedAlert.vcxproj -> WorkshopContent\AIBoost\Data\RedAlert.dll`)
- [x] Деплой: `RedAlert.dll` + `AITESTFLAGS.INI` → `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\`
- [ ] В игре: без файла — поведение как раньше (лог: «all AI test features ENABLED»)
- [ ] В игре: `DisableTanyaDrop=true` — нет Chinook/Hind, Танья пешком, нет пэдов под дроп
- [ ] В игре: `DisableAlliedHelicopters=true` — нет Longbow и экспансии helipad у союзников
- [ ] В игре: `DisableSovietPlanes=true` — нет MiG и ВПП у СССР

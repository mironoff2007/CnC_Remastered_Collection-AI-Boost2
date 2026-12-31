# SPEC: STRATEGY_SETTINGS.INI — все добавленные strategy/LLM настройки в отдельном файле (переименован из AITESTFLAGS.INI)

**Дата:** 2026-12-31
**Статус:** завершено
**Ветка:** lmstudio

## 1. Требование пользователя

«вынеси все ini настройки стратегий и ллм в отдельный файл AITESTFLAGS.INI, его переименуй, пусть там будет все что я добавил относительно оригинального AI 3.2 boost» + «назови типа startegy_settings».

Итог: `AITESTFLAGS.INI` переименован в `STRATEGY_SETTINGS.INI`; все 22 ключа, добавленные поверх оригинального AI-Boost 3.2 (Bast75, ветка `PublishedToSteam-3.2b-nov-2022`, сверено diff'ом с `WorkshopContent/AIBoost/CCDATA/AIBOOST.INI` того бранча), вынесены из `AIBOOST.INI [AIBoost]` в секцию `[StrategySettings]` нового файла; тестовые флаги переехали туда же в секции `[AITestFlags]`. `AIBOOST.INI` содержит только оригинальные настройки 3.2 (+ указатели-комментарии, куда переехали ключи).

## 2. Что переехало в [StrategySettings] (22 ключа + AILLMMaxTokens)

- **LM Studio:** AIUseLLM, AILLMEndpoint, AILLMModel, AILLMApiKey, AILLMSendMapImage, AILLMTimeoutMs, AILLMOnlyNavyMinWaterPercent, AILLMInfantryRushMaxBaseDist, AIInfantryRushChance, AILLMApplyStrategy, AILLMDebug; + AILLMMaxTokens (раньше не было ни в одном INI — только дефолт кода 8192; добавлен, чтобы файл был полным набором LLM-ручек).
- **Стратегии:** AIInfantryRush, AITankWaveMin, AIStrikeWaveMin, AIStrikeSamMarginPerSite, AIHarvesterGemPriority, AIHarvesterGemDistanceFactor, AISmallMapMaxCells, AITruckHuntContestRadius, AITruckHuntBaseRadius, AITankRushReservePercent, AITankRushMinTanksBeforeExpansion.

Значения перенесены текущие (деплоенный AIBOOST.INI == шаблон репозитория: AIUseLLM=true, endpoint 192.168.20.122:4234, model unsloth/qwen4-35b-a3b, timeout 300000 и т.д.). Тестовые флаги взяты из ДЕПЛОЕННОЙ копии (DisableTanyaDrop/DisableAlliedHelicopters/DisableSovietPlanes=false — пользователь вернул фичи; шаблон репозитория стоял на =true от теста 28.12). `AIStrategyMode` НЕ переезжал — это оригинальный ключ 3.2, остаётся в AIBOOST.INI.

## 3. Реализация

- `RULES.CPP`: новый `RulesClass::ProcessStrategySettings(CCINIClass&)` — читает `[StrategySettings]` из STRATEGY_SETTINGS.INI (дефолты Get_* == компайл-дефолты RULES.H); при отсутствии файла/секции явно сбрасывает все 23 ключа на дефолты + INFO-лог (паттерн LoadTestFlags). Дамп LLM-конфига («LLM config -> …») и WARN «AIUseLLM is FALSE» переехали из `General()` сюда. Из `General()` ([AIBoost]/MOREQOL) удалены 22 чтения, оставлены указатели-комментарии; диагностический комментарий про MISSING [AIBoost] обновлён. `LoadTestFlags` читает `[AITestFlags]` из того же файла (секция не переименовывалась), логи теперь ссылаются на STRATEGY_SETTINGS.INI.
- `RULES.H`: объявление `ProcessStrategySettings` рядом с `LoadTestFlags`; комментарии про AITESTFLAGS.INI/AIBOOST.INI обновлены.
- `INIT.CPP` (~331): `StrategySettingsINI.Load(CCFileClass("STRATEGY_SETTINGS.INI"), false)` + `Rule.ProcessStrategySettings(StrategySettingsINI)` + `Rule.LoadTestFlags(StrategySettingsINI)` — после `Rule.Process(MoreQoLINI)` (порядок: AIStrategyMode уже прочитан, когда LLM-дамп логируется).
- `GLOBALS.CPP` / `EXTERNS.H`: глобал `AITestFlagsINI` → `StrategySettingsINI` (единственные 3 ссылки в коде).
- Комментарии/логи HOUSE.CPP (1068, 10419, 10673, 13369, 13513, 13548, 13605) и LLMStrategist.cpp (8784): AITESTFLAGS.INI → STRATEGY_SETTINGS.INI.
- Шаблоны `WorkshopContent\AIBoost\CCDATA\`: `git mv AITESTFLAGS.INI STRATEGY_SETTINGS.INI` (история сохранена) + полное содержимое (шапка: что в файле и почему; [StrategySettings] с оригинальными комментариями и историей user-цитат; [AITestFlags] без изменений по смыслу). AIBOOST.INI: удалены 5 блоков перенесённых ключей, добавлена шапка-указатель + 3 указателя на месте блоков.

## 4. Решения

- **D1:** Имя — `STRATEGY_SETTINGS.INI` (верхний регистр, как все INI мода; пользователь: «назови типа startegy_settings»).
- **D2:** Секция `[AITestFlags]` сохранена как есть — минимум изменений кода; семантика «каждый ключ выключает фичу / Force включает» отдельна от продакшн-ручек `[StrategySettings]`.
- **D3:** Без fallback-чтения перенесённых ключей из AIBOOST.INI — чистое разделение. Риск «старый AIBOOST.INI + новая DLL» закрыт деплоем обоих INI одним пакетом; при отсутствии STRATEGY_SETTINGS.INI → компайл-дефолты (LLM off) + явный лог.
- **D4:** Значения тестовых флагов в шаблоне = деплоенные (все false), чтобы поведение в игре не изменилось после деплоя.
- **D5:** `AILLMMaxTokens=8192` добавлен в файл (code-only раньше) — completeness, значение = дефолт кода.

## 5. Деплой и проверка

- Сборка Release|Win32 ×2 (после правки строки лога в HOUSE.CPP): 0 errors. `WorkshopContent\AIBoost\Data\RedAlert.dll` 1586688 bytes, 22:30.
- Задеплоено в `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\`: `Data\RedAlert.dll` + `Data\RedAlert.pdb` (MD5/SHA256 сверены: 999C5ABF…C0FA57D4), `CCDATA\AIBOOST.INI` (29792 bytes), `CCDATA\STRATEGY_SETTINGS.INI` (11864 bytes); старый `CCDATA\AITESTFLAGS.INI` удалён из папки мода. Игра была закрыта.
- Ожидание при следующем запуске: в `aiboost-action.log` строки `RulesClass::ProcessStrategySettings: LLM config -> AIUseLLM=1 …` и `RulesClass::LoadTestFlags: STRATEGY_SETTINGS.INI loaded -> …`; при отсутствии файла — `… [StrategySettings] not found - compiled defaults (LM Studio OFF)`.
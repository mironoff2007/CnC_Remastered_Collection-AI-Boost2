---
name: find-aiboost-logs
description: Поиск и чтение логов мода AIBoost2 (aiboost-crash.log, aiboost-action.log) после запуска, зависания или вылета игры. Используй, когда нужны собственные логи мода: поведение ИИ, LLM-запросы, старт инстанса/CNC_Init, checkpoints загрузки сценария и CRASH REPORT. Дополняет find-crash-logs (там логи самой игры).
---

# Логи мода AIBoost2: где искать и как читать

## 1. Где лежат логи (порядок приоритета)

Логгер мода пишет в **каталог установки игры** (рядом с `InstanceServerG.exe` / `ClientG.exe`).
Порядок кандидатов в коде (`REDALERT\AIBOOST_LOG.CPP`, `OpenSink`): каталог exe → CWD → `%APPDATA%\AIBoost`.
На текущей машине это `F:\SteamLibrary\steamapps\common\CnCRemastered\`.

1. **`<game_dir>\aiboost-crash.log`** — открывать ПЕРВЫМ при любом вылете/зависании. Содержит:
   - строку `install: AIBoost crash reporter ... - VEH handle=...` при старте (доказательство, что crash-reporter установлен);
   - зеркалирование всех `WARN`/`ERROR`/`FATAL` из action-лога + start/stop маркеры;
   - 16 checkpoints загрузки сценария (`Read_Scenario_INI`);
   - блок **`CRASH REPORT`** при исключении: код исключения (напр. `0xC0000005`), адрес/регистры (EIP, ECX, EAX...), кадры стека, список модулей, raw stack.
2. **`<game_dir>\aiboost-action.log`** — полный трейс (уровень DEBUG и выше, все модули). Последняя строка перед обрывом = место, где встало/упало.
3. **Ротация по размеру**: crash — 4 МБ, action — 32 МБ; старый файл переименовывается в `<имя>.log.old`. **Всегда проверяй и `.old`** — нужная сессия может быть там.
4. Если файлов нет в каталоге игры — проверь `%APPDATA%\AIBoost\` и CWD процесса игры.
5. Отдельного `aiboost-llm.log` в текущей сборке НЕТ: LLM-трейс (стратегия, Reset, запросы) идёт в `aiboost-action.log` с модулем `[LLM]`.

## 2. Как найти `<game_dir>`

1. Если процесс жив (или висит после вылета):
   `Get-Process InstanceServerG, ClientG -ErrorAction SilentlyContinue | Select-Object Name, Path`
2. Проверьknown-путь: `F:\SteamLibrary\steamapps\common\CnCRemastered` (на этой машине).
3. Не нашли — ищи по всем дискам:
   `Get-PSDrive -PSProvider FileSystem | ForEach-Object { Get-ChildItem $_.Root -Filter 'aiboost-crash.log' -Recurse -Depth 5 -ErrorAction SilentlyContinue } | Select-Object FullName, LastWriteTime`
4. Совсем не нашли — DLL мода не загружалась; см. п.6.

## 3. Формат строк и время (важно для корреляции)

`[2026-12-26 12:24:35.707] [T390076] [WARN ] [RULES] текст сообщения`

- Время — **локальное** (`GetLocalTime`; на этой машине UTC+3). Логи самой игры в `<game_dir>\log\` — в **UTC**: при сопоставлении добавляй к ним +3 часа.
- `[T#####]` — ID потока (НЕ PID).
- Уровни (выровнены пробелом до 5 симв.): `DEBUG`, `INFO `, `WARN `, `ERROR`, `FATAL`. В grep ищи `\[WARN`, `\[ERROR`, `\[FATAL` (без хвостового пробела).
- Модули: `GENERAL, RULES, HOUSE, LOGIC, BUILDING, UNIT, AIRCRAFT, VESSEL, TEAM, TEAMTYPE, FACTORY, DISPLAY, MAP, TRIGGER, TECHNO, CARGO, FOOT, OBJECT, BASE, SESSION, DLL, LLM, PATHFIND, AI_NAVY, INI`.
- Логи **дописываются** между сессиями (append, без перезаписи). Границы сессий — строки `AIBoost logger ready, log directory: ...` и `install: AIBoost crash reporter ...`. Самая свежая сессия = последние блоки файла.

## 4. Рецепты чтения (PowerShell)

```powershell
$g = 'F:\SteamLibrary\steamapps\common\CnCRemastered'   # или найденный <game_dir>

# Последний CRASH REPORT (код, регистры, кадры):
Select-String -Path "$g\aiboost-crash.log" -Pattern 'CRASH REPORT' -Context 0,80 | Select-Object -Last 1
# ...или просто хвост файла:
Get-Content "$g\aiboost-crash.log" -Tail 120

# Все предупреждения/ошибки последней сессии:
Select-String -Path "$g\aiboost-action.log" -Pattern '\[WARN |\[ERROR|\[FATAL' | Select-Object -Last 50

# Жизненный цикл инстанса (сколько матчей, где застряло):
Select-String -Path "$g\aiboost-action.log" -Pattern 'CNC_Init START|CNC_Start_Instance_Variation|Read_Scenario|Read_INI COMPLETED'

# Границы сессий / факт установки crash-reporter:
Select-String -Path "$g\aiboost-crash.log" -Pattern 'logger ready|install: AIBoost'
```

## 5. Корреляция с логами игры и путями мода

- `<game_dir>\log\` — логи движка (UTC, **перезаписываются** каждой сессией — копируй сразу): `InstanceServerLog_Client0.txt` (в нём видно, какой DLL загружен — путь должен содержать `AIBoost2\Data\REDALERT.DLL`), `InstanceServerErrorLog_Client0.txt` и т.п.
- Zip краш-репорта Petroglyph: `%APPDATA%\CnCRemastered\InstanceServerG-exe_<дата>_<время>_<pid>.zip` (удаляется после успешной отправки).
- Мод деплоится в `%USERPROFILE%\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\` (`Data\RedAlert.dll` + `Data\RedAlert.pdb`, конфиг `CCDATA\AIBOOST.INI`).
- **ВНИМАНИЕ:** `RedAlert.dll` в самом каталоге игры (`F:\...\CnCRemastered\RedAlert.dll`) — это родной DLL игры 2024 года, НЕ мод. Не анализируй его и не сверяй по нему.

## 6. Диагностика "логов нет / лог пустой"

- В `aiboost-crash.log` НЕТ строки `install: AIBoost crash reporter` → DLL не загрузилась или загружен старый билд. Проверь:
  1. MD5 `%USERPROFILE%\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\RedAlert.dll` против сборки в `WorkshopContent\AIBoost\Data\`;
  2. путь загруженной DLL в `<game_dir>\log\InstanceServerLog_Client0.txt`.
- В action-логе нет строк за нужный промежуток → сессия не писалась (см. границы сессий, п.3) или файл ушёл в `.old`.
- Если `aiboost-crash.log` содержит ТОЛЬКО блок `CRASH REPORT` без маркеров — это известная аномалия (26.12.2026); сам отчёт при этом достоверен, а трейс ищи в `aiboost-action.log` за то же время.

## 7. Формат отчёта пользователю

- Точный путь к найденным логам + `LastWriteTime` (и размер).
- При краше: код исключения, падающий адрес, регистры и верхние кадры из `CRASH REPORT`; время последнего события в action-логе.
- Вывод: на каком этапе всё встало (старт инстанса, загрузка сценария, игровой тик) и какая подсистема виновата (модуль в скобках).
---
name: find-crash-logs
description: Поиск, чтение и первичный анализ крашлогов при вылетах игры или приложения во время разработки и тестирования. Используй этот навык, когда пользователь сообщает о вылете (crash), зависании или просит проверить логи ошибок.
---

# Инструкция по поиску и анализу крашлогов

Если во время тестирования сборки произошел вылет, выполни следующие шаги строго по порядку:

## 0. Сначала найди каталог установки игры

Логи CnCRemastered лежат **рядом с exe игры**, а не в Documents. Каталог зависит от машины и библиотеки Steam
(на текущей машине это `F:\SteamLibrary\steamapps\common\CnCRemastered\`). Определи путь автоматически:

1. Если игра запущена (или висит процесс после вылета):
   `Get-Process ClientG, InstanceServerG, ClientLauncherG -ErrorAction SilentlyContinue | Select-Object Name, Path`
2. Если не запущена — ищи по библиотекам Steam и реестру:
   - `Get-ChildItem <диск>:\SteamLibrary\steamapps\common\CnCRemastered` (проверь все диски; пути библиотек лежат в `libraryfolders.vdf`)
   - Реестр: `Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*' | Where-Object DisplayName -match 'Command.*Conquer'`

Далее `<game_dir>` = найденный каталог установки (там лежат `ClientG.exe`, `InstanceServerG.exe`).

## 1. Где искать логи (по приоритету)

1. **Крашлог мода AIBoost2 (первый источник при вылете с модом):**
   - `<game_dir>\aiboost-crash.log` — кастомный логгер мода: инициализация DLL, старт инстанса/карты, шаги ИИ. Обрывается на последнем событии перед падением.
   - `<game_dir>\aiboost-action.log` — полный трейс мода (все модули, включая `[LLM]`); отдельного `aiboost-llm.log` в текущей сборке нет. Формат строк, ротация `.old` и рецепты чтения — в скиле `find-aiboost-logs`.
2. **Логи самой игры:** `<game_dir>\log\` (пишутся при каждом запуске, **перезаписываются новой сессией** — копируй сразу после вылета):
   - `LogFileErrors_0.txt`, `InstanceErrorLog_<N>.txt`, `InstanceServerErrorLog_Client0.txt` — ошибки;
   - `LogFile_0.txt`, `InstanceServerLog_Client0.txt`, `InstanceLog_<N>.txt` — основной ход игры;
   - `EventsLog_*.txt`, `StructureLog_*.txt`, `CnCDLL_Log_*.txt`, `Missing_Models_0.txt`, `Missing_Textures_0.txt` — события, структуры, ресурсы.
3. **Временный zip краш-репорта Petroglyph:** `%APPDATA%\CnCRemastered\InstanceServerG-exe_<дата>_<время>_<pid>.zip`.
   Создается при вылете и **удаляется после успешной отправки на сервер** — если файл еще есть, распакуй его (`Expand-Archive`) и анализируй содержимое (дампы/логи внутри).
4. **Системные дампы Windows (если игра упала без краш-репортера Petroglyph):**
   - `%LOCALAPPDATA%\CrashDumps\` — `.dmp` файлы с именем процесса (`ClientG.exe`, `InstanceServerG.exe` и т.п.);
   - Журнал событий Windows: `Get-WinEvent -FilterHashtable @{LogName='Application'; Level=2; StartTime=<время_краша-5мин>} | Format-List TimeCreated, ProviderName, Message`.
   ВНИМАНИЕ: при вылобе через краш-репортер Petroglyph записи в журнале событий и CrashDumps может НЕ быть — ориентируйся по пунктам 1–3.

## 2. Как анализировать найденный лог
1. Открой самый свежий файл по времени модификации (`LastWriteTime`) из приоритетного списка.
2. Прочитай последние 50–100 строк: ошибка обычно в самом конце, перед обрывом записи. Для `aiboost-crash.log` последнее записанное событие = точка падения (например, обрыв на `CNC_Start_Instance_Variation START` = падение при загрузке карты/инстанса).
3. Сопоставь время краша с файлами в `<game_dir>\log\` (`*ErrorLog*.txt`) — там может быть дублирующая запись ошибки.
4. Если обнаружен `.dmp` или zip краш-репорта, но текстового лога нет — сообщи пользователю точный путь к дампу и укажи, на каком этапе (запуск, загрузка карты, игровой тик) предположительно произошел сбой.

## 3. Формат отчета
- Укажи точный путь к найденному файлу лога и время его создания/модификации.
- Приведи ключевую строку ошибки или стек вызовов (для `.dmp` — модуль и смещение падения).
- Предложи конкретную правку в коде, вызвавшем падение (исходники мода — в репозитории проекта; DLL собирается в `<game_dir>\RedAlert.dll` и в `Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\`).

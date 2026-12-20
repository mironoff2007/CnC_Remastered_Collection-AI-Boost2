---
name: build-deploy-mod
description: Сборка мода AIBoost (RedAlert.dll) через MSBuild и деплой в папку мода CnC Remastered, чтобы изменения вступили в силу в игре. Используй этот навык, когда пользователь просит собрать/задеплоить мод, проверить правку в игре или сообщает, что изменения "не работают" в игре.
---

# Сборка и деплой мода AIBoost2

Цепочка: `MSBuild → WorkshopContent\AIBoost\Data\RedAlert.dll → Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\`.
Пока DLL не скопирована в папку мода, игра продолжает грузить СТАРУЮ сборку — это самая частая причина «правки не работают».

## 0. Предусловия

1. **Игра должна быть закрыта** — иначе `RedAlert.dll` заблокирован и копирование упадёт с «отказано в доступе»:
   ```powershell
   Get-Process ClientG,InstanceServerG,ClientLauncherG -ErrorAction SilentlyContinue | Select-Object Name,Id,Path
   ```
   Если процессы есть — попроси пользователя закрыть игру (или заверши их только по явной просьбе).
2. Рабочий каталог — корень репозитория:
   `C:\Users\msi_b150i\Documents\GitHub\heli_soind_synt\CnC_Remastered_Collection-AI-Boost2`

## 1. Сборка (Release | Win32)

```powershell
& "F:\Program Files\VS\MSBuild\Current\Bin\MSBuild.exe" "REDALERT\RedAlert.vcxproj" `
  /p:Configuration=Release /p:Platform=Win32 /m /v:m /nologo
```

- Проект мода — **REDALERT** (`RedAlert.vcxproj`), toolset v143. TIBERIANDAWN для RA-мода не нужен (его вывод уходит в `bin\Win32\`).
- Успех = строка `RedAlert.vcxproj -> ...\WorkshopContent\AIBoost\Data\RedAlert.dll`.
- **Известный транзиентный сбой:** `error MSB6003: Не удалось запустить ... "CL.exe" ... сопоставленной секцией` (ERROR_USER_MAPPED_FILE). Это не ошибка кода — просто **запусти ту же команду повторно**. Если повторяется: закрой Visual Studio / антивирусную карантина и попробуй ещё раз.
- Ошибки компиляции ищи фильтром `error C`:
  ```powershell
  ... | Select-String -Pattern "error|Build succeeded"
  ```

## 2. Куда собирается

`OutDir` в vcxproj = `..\WorkshopContent\AIBoost\Data\`, то есть:

```
<repo>\WorkshopContent\AIBoost\Data\RedAlert.dll   (+ .pdb, .lib, .exp)
```

Это **исходная точка деплоя**, а не папка игры. В корне игры лежит ванильная `RedAlert.dll` (2024 года) — её НЕ трогать и НЕ перезаписывать.

## 3. Деплой в папку мода

Папка мода (на этой машине):
```
C:\Users\msi_b150i\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\
```
Если пользователь играет под другим профилем/машиной — найди её так:
```powershell
Get-ChildItem "$env:USERPROFILE\Documents\CnCRemastered\Mods" -Recurse -Filter "ccmod.json" | Select-Object DirectoryName
```

Копируем DLL и PDB (PDB нужен для отладки/символов крашей):
```powershell
$src = "<repo>\WorkshopContent\AIBoost\Data"
$dst = "$env:USERPROFILE\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data"
Copy-Item "$src\RedAlert.dll" $dst -Force
Copy-Item "$src\RedAlert.pdb" $dst -Force
```

`.lib`/`.exp` в папку мода не нужны (они только для линковки).

## 4. Проверка деплоя (обязательно)

Сверь размер и время — они должны совпадать со свежей сборкой:
```powershell
Get-Item "<repo>\WorkshopContent\AIBoost\Data\RedAlert.dll", `
         "$env:USERPROFILE\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\RedAlert.dll" |
  Select-Object FullName,Length,LastWriteTime
```
Если в папке мода стоит более старый файл — деплой не прошёл (чаще всего: игра запущена и держит DLL).

## 5. Проверка в игре

1. Запустить игру → сквармиш/карта с ИИ (LLM-анализ запускается только у домов `!IsHuman && IsBaseBuilding`).
2. Дальше смотреть логи по навыку **find-crash-logs**; основной файл действий мода:
   `<game_dir>\aiboost-action.log` (полный трейс всех действий), дубликаты WARN+ в `<game_dir>\aiboost-crash.log`.
3. Быстрая проверка, что новая DLL действительно загрузилась: в шапке `aiboost-action.log` должно быть
   `AIBoost action log started` со свежим временем и путями логов; если файл не появился — смотри
   `%APPDATA%\AIBoost\` (запасной каталог логгера).

## 6. Частые проблемы

| Симптом | Причина / действие |
|---|---|
| `MSB6003 ... CL.exe ... сопоставленной секцией` | Транзиентный сбой MSBuild — повторить сборку; закрыть VS/антивирус |
| Копирование: «отказано в доступе» | Игра запущена и держит `RedAlert.dll` — закрыть игру |
| Правки не видны в игре | Не сделан шаг 3 (деплой) или не сверен шаг 4 |
| Логи не появляются | Проверить `%APPDATA%\AIBoost\`; убедиться, что DLL из папки мода, а не ванильная из корня игры |
| В логе `[AIBoost] section MISSING` / `AIUseLLM=0` | Игра не читает `CCDATA\AIBOOST.INI` мода — проверить активацию мода и наличие секции `[AIBoost]` |

## 7. Замечания по git

Сборка пачкает отслеживаемые бинарники (`*.obj`, `*.tlog`, `WorkshopContent\**\RedAlert.*`).
Перед коммитом добавляй только исходники, например:
```powershell
git add REDALERT/AIBOOST_LOG.CPP REDALERT/AIBOOST_LOG.H REDALERT/HOUSE.CPP REDALERT/RULES.CPP REDALERT/LLMStrategy.cpp REDALERT/DLLInterface.cpp
```

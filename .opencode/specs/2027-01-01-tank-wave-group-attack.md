# SPEC: Танковая волна бьёт группой — общий штурм у waypoints + удержание резерва

- **Status:** COMPLETE (раунд 4: 02.01.2027 — настоящий attack-move к ОБЩЕЙ точке сбора вместо MISSION_ATTACK; сборка OK, деплой сверен)
- **Date:** 2027-01-01
- **Repo:** CnC_Remastered_Collection-AI-Boost2 (мод AIBoost, RedAlert.dll)

---

## 1. Цель (цитата пользователя 01.01)

«бот отправляет танки и они растягиваются сильно, доходят по одному и их
легко по одному расстреливать, надо держать их группой».

## 2. Диагноз (код + лог 01.01 14:12–14:23, дом 13 vs 12, TANK_RUSH)

**Причина 1 — одиночный peel-off у кольца.** `StratOrderTankRush` (LLMStrategist.cpp):
каждый танк в радиусе 10 клеток (Chebyshev) от waypoints переключается в
`MISSION_ATTACK` на `rushTgt` (здания/трек в глубине базы). Waypoints стоит в 12
клетках от базы противника (фланк) или в «окне» (кольцо 4..16), т.е. кольцо
peel-off лежит ПРЯМО в зоне огня защит. Ведущий танк один бежит на орудия и
погибает; следующий пересекает кольцо — и так далее. Волна растягивается от
waypoints до цели, защитник расстреливает её по одному танку.

**Причина 2 — поштучная подпитка (trickle).** `readyCount` считает ВСЕ свободные боевые машины,
включая уже вступившие в бой на дальней стороне. Пока волна дерётся, каждая
новая танк из цеха отправляется в бой ОДИН (readyCount остаётся >= waveMin) и
один же погибает. Лог 01.01: цикл `wave away - 4/4` → `holding - 3/4` →
свежий танк → `wave away - 4/4` повторяется каждые ~30 с.

## 3. Дизайн (REDALERT/LLMStrategist.cpp, StratOrderTankRush)

### F1 — GROUP ATTACK GATE (общий штурм)

Двухпроходный dispatch:

1. Проход 1: считает `marchCount` (свободные танки волны НЕ в бою) и
   `ringCount` (из них в кольце <= 10 клеток от waypoints).
2. Таймер кольца `g_RingSinceMs[hid]`: стартует когда первый марширующий танк
   вошёл в кольцо, сбрасывается когда кольцо опустело (новая волна = новая
   сборка). Сброс также в `LLMStrategist_NewMatch`.
3. Ворота: `gateOpen = (ringCount >= min(marchCount, waveMin)) || таймаут
   STRAT_RING_TIMEOUT_MS=25s от первого входа в кольцо`. Ворота не дают
   растягиваться: пока волна не собралась (или не истёк safety-valve для
   заблокированного отставшего), ни один танк ОДИН на цель не бежит.
4. Проход 2:
   - в бою (`MISSION_ATTACK` + legal TarCom) — не трогаем (SPEC 2026-12-29 R3);
   - дальше кольца 10 — `MISSION_MOVE` на waypoints;
   - в кольце и ворота открыты — `MISSION_ATTACK` на `rushTgt` (ВМЕСТЕ, одним
   тиком на всех);
   - в кольце, ворота закрыты — `MISSION_GUARD_AREA` на waypoints (держать
   позицию, отстреливаться — тот же паттерн, что base-hold), а не stand idle.

### F2 — RESERVE HOLD (без одиночных подпиток)

`engagedCount` = свободные танки волны в бою (ATTACK + legal TarCom);
`reserveCount = readyCount - engagedCount`. Условие hold расширяется:

```
readyCount < waveMin  ||  (engagedCount > 0 && reserveCount < waveMin)
```

Пока основная волна ещё в бою и резерв меньше размера волны — резерв стоит
базы (GUARD_AREA). Резерв выходит ТОЛЬКО батчем: когда волна в бою погибла
(engaged == 0) либо резерв сам дорос до полноценной волны (AITankWaveMin).
Так бот шлёт волны по AITankWaveMin+ машин вместо поштучной подпитки.

### Состояние

- `static DWORD g_RingSinceMs[HOUSE_COUNT]` + `STRAT_RING_TIMEOUT_MS=25000`
  (возле `g_RushSide`), сброс в `LLMStrategist_NewMatch`.
- Логи (троттл 30 с): hold теперь печатает `(N engaged, M reserve)`;
  `group massing at the waypoint - X/Y in the ring, attack gate closed`;
  `group attack - N marching tanks, M in the ring (gate open)`.

## 4. Ожидаемое поведение в игре

1. Волна собирается у базы (существующий hold), выходит батчем >= AITankWaveMin.
2. Марш к waypoints вся группа вместе; у waypoints собираются в кольцо и атакуют
   ЦЕЛЬ ВМЕСТЕ (раньше ведущие танки умирали по одному у орудий).
3. Пока волна дерётся, новые танки с заводов стоят базы и уходят следующей
   пачкой; поштучной подпитки в бой больше нет.
4. Заблокированный отставший не вешает волну: через 25 с ворота открываются
   принудительно.

## 5. Верификация

- Сборка: MSBuild Release|Win32 REDALERT\RedAlert.vcxproj → WorkshopContent\AIBoost\Data\RedAlert.dll.
- Деплой: %USERPROFILE%\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\ (игра закрыта).
- В игре/логе: строки `holding the wave ... (N engaged, M reserve)` вместо
  цикла `wave away 4/4 -> holding 3/4 -> wave away 4/4`; `group massing`/
  `group attack` у кольца; танки входят в бой одной группой.

---

## 6. РАУНД 2 (01.01, матч 15:33–15:40): ring+gate не сработал → синхронный групповой штурм

### 6.1 Что показал лог (раунд 1 не помог)

- `group attack` НЕ появилась ни разу — ворота атаки не открывались.
- `group massing - 1/4..1/5 in the ring` — в кольцо сбора танки входили ПО
  ОДНОМУ (колонна растянулась на 34-клеточном марше), а кольцо (10 клеток
  вокруг окна у базы игрока) лежало В ЗОНЕ ОРУДИЙ защитника — собирающиеся
  танки расстреливались по одному.
- **Hold-ветка рвала волну**: каждая гибель/временный engage (движковый
  `Override_Mission(MISSION_ATTACK)` при блокировке пути стеной,
  DRIVE.CPP:1129) запускал reserve hold → hold-ветка отзвала ВСЕ марширующие
  танки (на связанной карте все SIDE_HOME) обратно на базу GUARD_AREA →
  кольцо опустело → таймер ворот сброшен → волна снова маршировала → то же
  самое. Фактически в бой шёл один танк, остальные ездили туда-обратно.

### 6.2 Раунд 2 — что сделано (REDALERT/LLMStrategist.cpp)

**F1 — SYNCHRONIZED GROUP CHARGE** (вместо ring+gate): вся волна получает
ОДИН И ТОТ ЖЕ приказ MISSION_ATTACK на rushTgt В ОДИН И ТОТ ЖЕ тик.
MISSION_ATTACK = attack-move: танки продвигаются группой, останавливаются и
отстреливают всё, что блокирует путь (стены, орудия, юниты), и сходятся к
общей цели группой. Никакого ожидания под огнём, никаких одиночных отрывов.
Танк, у которого цель умерла (TarCom не legal), пробрасывается сквозь
engaged-skip и присоединяется к группе на новом rushTgt. Полностью удалены:
ring-подсчёт, g_RingSinceMs, STRAT_RING_TIMEOUT_MS, ворота, логи massing/gate.

**F2 — HOLD БОЛЬШЕ НЕ ОТЗЫВАЕТ ПОЛЕВЫЕ TANКИ**: в hold-ветке свободный
нетронутый танк дальше 10 клеток от своей базы — часть марширующей волны:
ему поддерживается MISSION_MOVE на waypoint (не GUARD_AREA на базу!).
GUARD_AREA у базы получают только домашние резервы (≤10 клеток от базы).
Мостовой push через водную преграду (SPEC 2026-12-29 R2) не изменён.

**F3 — RESERVE HOLD сохранён** (без поштучной подпитки): пока волна в бою и
резерв < AITankWaveMin, резерв стоит базы и выходит только пачкой.

### 6.3 Ожидаемое поведение

Волна выходит батчем ≥ AITankWaveMin, идёт и дерётся группой (attack-move),
новые танки не подкидываются по одному; в логе нет цикла
`holding → wave away → holding` с отзывами марширующих.

---

## 7. РАУНД 4 (02.01, лог сессии 23:50→00:03): причина найдена — MISSION_ATTACK НЕ является attack-move; настоящий attack-move к ОБЩЕЙ точке

### 7.1 Истинная причина растянутой цепи (подтверждена кодом движка)

Раунды 2–3 починили shuttle и поштучную подпитку, но оставили неверный приказ.
В этом движке `MISSION_ATTACK` (DEFINES.H:1010-1041) означает «атакуй
БЛИЖАЙШЕГО врага», и каждый юнит затем сам выбирает СВОЮ огневую клетку через
`Approach_Target` (UnitClass::Approach_Target UNIT.CPP:5577 →
DriveClass::Approach_Target): танки расходятся цепочкой по разным клеткам
подхода и приходят/дерутся по одному. Comment раунда 2 «MISSION_ATTACK =
attack-move» был неверной предпосылкой.

Настоящий attack-move движка — это `MISSION_MOVE` к ОБЩЕЙ точке + флаг
`AttackMove = 1` + `RememberedNavCom = dest`: именно так его строит
обработчик MEGAMISSION (EVENT.CPP:753-793) для player-команды. Прямой
`Assign_Mission(MISSION_ATTACKMOVE)` из кода мода НЕ конвертируется
(конвертация живёт только в event-пути), поэтому флаги выставляются вручную.
Механика флага: TechnoClass::AI (TECHNO.CPP:2642-2758) — цель в пределах
THREAT_RANGE захватывается на ходу (`AttackMoveEnterAttackMode`), после гибели
цели `FootClass::Mission_Attack` (FOOT.CPP:606-610) возвращает юнит к
`AttackMoveEnterMoveMode` → движение к RememberedNavCom; прибытие/потеря пути →
`ResetAttackMove` + idle (FOOT.CPP:503-529). Флаг сбрасывает ТОЛЬКО
`ResetAttackMove` (TECHNO.CPP:7775-7811) — устаревший RememberedNavCom после
переназначения тянул бы юнит на старую точку (механизм shuttle раунда 2).

### 7.2 Что сделано (REDALERT/LLMStrategist.cpp)

**F1 — helper `StratAttackMove(u, dest)`**: `ResetAttackMove(0)` →
`Assign_Target(TARGET_NONE)` → `Assign_Destination(dest)` →
`Assign_Mission(MISSION_MOVE)` → `AttackMove = 1` → `RememberedNavCom = dest`.
Порядок повторяет переходы самого движка (AttackMoveEnterMoveMode +
MEGAMISSION-конверсия); сброс флага ВСЕГДА первым — никакого stale-состояния.

**F2 — ОБЩАЯ точка сбора `rushDest`**: клетка rushTgt
(`::As_Target(As_Cell(rushTgt))`, TARGET.CPP:496 — клеточная цель валидна даже
после гибели объекта, волна не растворяется в среднем марше), фолбэк —
flank/window waypoint. Вся волна получает ОДИН И ТОТ ЖЕ attack-move в ОДИН И
ТОТ ЖЕ тик к ОДНОЙ И ТОЙ ЖЕ клетке: марш плотной группой, огонь на ходу по
всему в THREAT_RANGE, сходка в общей точке.

**F3 — hold-ветка не трогает attack-move юниты**: `if (u->AttackMove) continue;`
сразу после MISSION_ATTACK-skip — отозвать/переназначить marcher теперь
невозможно в принципе (шuttle исключён механически). Bridgehead-юниты за
водной преградой получают `StratAttackMove(rushDest)` вместо
Assign_Target+MISSION_ATTACK; дальние марширующие (>10 от базы) —
attack-move на waypoint (огонь на ходу) вместо слепого MOVE.

**F4 — engagedCount считает attack-move как бой**: условие
`(MISSION_ATTACK && legal TarCom) || (AttackMove && legal RememberedNavCom)`.
Без этого волна в attack-move (Mission == MISSION_MOVE) считалась бы «не в
бою», и reserve hold не срабатывал бы, пока вся волна уже ушла (потеря
резерв-удадержания раунда 3).

**F5 — диспетч без churn**: engaged-дуэлянты не трогаются (R3); юниты уже в
attack-move к ТЕКУЩЕМУ rushDest пропускаются (захваченные по пути цели не
сбрасываются); смена rushTgt → новая rushDest → приказ переиздаётся.
Фолбэк при `Rule.AttackMoveCommandAllowed == 0` (по умолчанию 1,
RULES.H:375): обычный MOVE к общей точке — всё равно без fan-out.

**Лог**: `wave away ... [group attack-move]` (маркер новой ветки, троттл 30 с).

### 7.3 Верификация

- Сборка: MSBuild Release|Win32 REDALERT\RedAlert.vcxproj → 0 errors,
  WorkshopContent\AIBoost\Data\RedAlert.dll.
- Деплой: %USERPROFILE%\Documents\CnCRemastered\Mods\Red_Alert\AIBoost2\Data\
  (игра закрыта; DLL+PDB, 1600512 bytes, 02.01.2027 05:56 — размеры/время
  сверены со сборкой).
- В игре/логе: `wave away ... [group attack-move]`; танки выходят и
  сходятся в точку ЦЕПЬЮ НЕ РАСТЯГИВАЯСЬ, в бой входят группой; в
  aiboost-action.log нет возвратов marchers на базу во время hold.
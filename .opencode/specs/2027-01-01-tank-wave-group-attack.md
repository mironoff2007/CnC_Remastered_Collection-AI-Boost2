# SPEC: Танковая волна бьёт группой — общий штурм у waypoints + удержание резерва

- **Status:** COMPLETE (реализовано 01.01.2027, сборка + деплой OK, игровая проверка — в сессии)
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
# -*- coding: utf-8 -*-
"""
Запуск Command & Conquer Remastered (Red Alert) с диска F.

Использование:
    python launch_game.py            # запустить игру
    python launch_game.py --restart  # убить старые процессы и запустить заново
    python launch_game.py --steam    # запустить через Steam (steam://run/1213210)

Примечание: прямого ключа командной строки для Skirmish у игры нет —
скрипт запускает игру до главного меню, дальше выбирается Skirmish в UI.
"""

import os
import subprocess
import sys
import time

if hasattr(sys.stdout, "reconfigure"):
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass

# --- Настройки -------------------------------------------------------------

GAME_DIR = r"F:\SteamLibrary\steamapps\common\CnCRemastered"
LAUNCHER = "ClientLauncherG.exe"          # лаунчер игры (сам подхватывает Steam)
STEAM_APP_ID = "1213210"                  # appid C&C Remastered
GAME_PROCESSES = ("ClientG", "InstanceServerG", "ClientLauncherG")

# --- Функции ----------------------------------------------------------------


def find_game_dir() -> str:
    """Возвращает папку игры; если стандартного пути нет — ищет на диске F."""
    if os.path.isfile(os.path.join(GAME_DIR, LAUNCHER)):
        return GAME_DIR

    print(f"[!] Папка не найдена: {GAME_DIR}, ищу на диске F...")
    for root, dirs, files in os.walk("F:\\"):
        # не уходим вглубь мусорных каталогов
        dirs[:] = [d for d in dirs if d.lower() not in
                   ("$recycle.bin", "windows", "system volume information")]
        if LAUNCHER in files and root.lower().endswith("cncremastered"):
            print(f"[+] Найдено: {root}")
            return root
    raise FileNotFoundError("CnCRemastered не найден на диске F")


def kill_old_processes() -> None:
    """Завершает старые процессы игры, если они запущены."""
    import ctypes
    killed = []
    for name in GAME_PROCESSES:
        r = subprocess.run(
            ["taskkill", "/IM", f"{name}.exe", "/F"],
            capture_output=True, text=True)
        if r.returncode == 0:
            killed.append(name)
    if killed:
        print(f"[*] Завершены старые процессы: {', '.join(killed)}")
        time.sleep(1)


def is_running() -> bool:
    r = subprocess.run(["tasklist"], capture_output=True, text=True)
    return any(p in r.stdout for p in GAME_PROCESSES)


def launch(game_dir: str, via_steam: bool) -> None:
    if via_steam:
        print(f"[*] Запускаю через Steam (appid {STEAM_APP_ID})...")
        os.startfile(f"steam://run/{STEAM_APP_ID}")
        return

    exe = os.path.join(game_dir, LAUNCHER)
    print(f"[*] Запускаю: {exe}")
    subprocess.Popen([exe], cwd=game_dir)


def main() -> int:
    args = sys.argv[1:]
    restart = "--restart" in args
    via_steam = "--steam" in args

    try:
        game_dir = find_game_dir()
    except FileNotFoundError as e:
        print(f"[ОШИБКА] {e}")
        return 1

    if is_running():
        if restart:
            kill_old_processes()
        else:
            print("[!] Игра уже запущена. Используй --restart для перезапуска.")
            return 0

    launch(game_dir, via_steam)

    # Ждём появления процесса игры и сообщаем результат
    for _ in range(15):
        time.sleep(1)
        if is_running():
            print("[+] Игра запущена. Skirmish выбирается в главном меню.")
            return 0

    print("[?] Процесс не появился через 15 секунд — проверь, что Steam запущен "
          "(или попробуй --steam / --restart).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
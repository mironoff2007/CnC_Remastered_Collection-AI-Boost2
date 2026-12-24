# -*- coding: utf-8 -*-
"""
Полная UI-автоматизация Skirmish в Command & Conquer Remastered (Red Alert).

Цепочка:
    1. Запуск ClientG.exe с аргументами лаунчера (GAME_INDEX=0 REDALERT) — диск F.
    2. Ожидание окна игры и главного меню (проверка по цвету пикселей кнопок).
    3. Клик «СХВАТКА/МНОГОПОЛЬЗОВАТЕЛЬСКАЯ ИГРА».
    4. Ожидание лобби схватки, клик «Начать» — запуск боя (человек против ИИ).

Использование:
    python auto_skirmish.py              # запустить и довести до старта сквармиша
    python auto_skirmish.py --restart    # убить старые процессы игры и начать заново
    python auto_skirmish.py --watch-log  # после «Начать» ждать строку COMPLETED в aiboost-action.log

Зависимости: pip install pyautogui pillow
Координаты откалиброваны под разрешение 1920x1080 (окно игры масштабируется автоматически).
"""

import ctypes
import os
import subprocess
import sys
import time

# --- Настройки ---------------------------------------------------------------

GAME_DIR = r"F:\SteamLibrary\steamapps\common\CnCRemastered"
CLIENT_EXE = "ClientG.exe"
LAUNCH_ARGS = ["GAME_INDEX=0", "REDALERT"]  # ровно то, что передаёт ClientLauncherG для Red Alert
WINDOW_TITLE_SUBSTR = "Red Alert"
GAME_PROCESSES = ("ClientG", "InstanceServerG", "ClientLauncherG")

# Эталонная раскладка меню/лобби в 1920x1080 (координаты центра элементов)
REF_W, REF_H = 1920, 1080
PT_MENU_SKIRMISH = (960, 541)    # кнопка «СХВАТКА/МНОГОПОЛЬЗОВАТЕЛЬСКАЯ ИГРА»
PT_LOBBY_START = (1520, 990)     # кнопка «Начать» в лобби

# Точки для проверки состояния экрана по цвету (RGB-эталон с реальных скриншотов):
#   A: центр кнопки Skirmish в меню — ярко-красный (154,0,0); в лобби — серо-голубой (99,106,119)
#   C: верхняя кнопка меню «НАЧАТЬ НОВУЮ ИГРУ» — красный (139,0,0); на заставке — тёмная рамка
#   D: левый слот игрока в лобби — красный; в меню — чёрный фон вне панели
PT_CHECK_MENU_A = (960, 541)
PT_CHECK_MENU_C = (960, 380)
PT_CHECK_LOBBY_D = (500, 300)

TIMEOUT_WINDOW = 150     # сек на появление окна игры после клика по Red Alert (на одну попытку)
TIMEOUT_MENU = 180       # сек на отрисовку главного меню
TIMEOUT_LOBBY = 60       # сек на появление лобби схватки
DEBUG_DIR = os.path.join(os.environ.get("TEMP", "."), "auto_skirmish_debug")

# Найдённое окно игры (hwnd, rect) — заполняется в wait_game_window
GAME_WIN = None


# --- Низкоуровневые помощники -------------------------------------------------

def make_dpi_aware() -> None:
    """Физические пиксели вместо виртуальных (иначе координаты кликов съезжают при масштабе 125%)."""
    try:
        ctypes.windll.shcore.SetProcessDpiAwareness(2)
    except Exception:
        ctypes.windll.user32.SetProcessDPIAware()


def find_game_window(substr: str = WINDOW_TITLE_SUBSTR):
    """Возвращает (hwnd, rect) видимого окна с подстрокой в заголовке."""
    user32 = ctypes.windll.user32

    class RECT(ctypes.Structure):
        _fields_ = [("left", ctypes.c_long), ("top", ctypes.c_long),
                    ("right", ctypes.c_long), ("bottom", ctypes.c_long)]

    result = []
    EnumProc = ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_ssize_t)

    def cb(hwnd, _):
        if not user32.IsWindowVisible(hwnd):
            return True
        length = user32.GetWindowTextLengthW(hwnd)
        buf = ctypes.create_unicode_buffer(length + 1)
        user32.GetWindowTextW(hwnd, buf, length + 1)
        title = buf.value
        # Исключаем браузерные окна: заголовок вкладки Chrome/Edge может содержать
        # "red alert" (поиск пользователя) и ложно матчиться как игонное окно.
        low = title.lower()
        if "chrome" in low or "google" in low or "edge" in low or "firefox" in low or "mozilla" in low:
            return True
        if substr.lower() in low:
            # Свёрнутое (iconic) окно игрыaccept по одному заголовку: размер у
            # minimise-нного окна микроскопический (-32000,-32000 / 199x34), но
            # это именно игонное окно - wait_game_window развернёт его через
            # SW_RESTORE и перезапросит rect. Служебные окна с таким заголовком
            # не встречаются, так что接受 iconic по заголовку безопасно.
            if user32.IsIconic(hwnd):
                result.append((hwnd, (0, 0, 0, 0)))
                return True
            r = RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            w, h = r.right - r.left, r.bottom - r.top
            # отбрасываем скрытые служебные окна (позиция за экраном, микроразмер)
            if w >= 640 and h >= 400:
                result.append((hwnd, (r.left, r.top, w, h)))
        return True

    user32.EnumWindows(EnumProc(cb), 0)
    return result[0] if result else None


def restore_window(hwnd) -> None:
    """Разворачивает свёрнутое окно в нормальный размер (SW_RESTORE) и ждёт кадра."""
    user32 = ctypes.windll.user32
    if user32.IsIconic(hwnd):
        user32.ShowWindow(hwnd, 9)      # SW_RESTORE
        time.sleep(0.5)


def bring_to_front(hwnd) -> None:
    user32 = ctypes.windll.user32
    restore_window(hwnd)
    user32.ShowWindow(hwnd, 5)          # SW_SHOW
    user32.SetForegroundWindow(hwnd)
    time.sleep(0.7)


def kill_game_processes() -> None:
    for name in GAME_PROCESSES:
        subprocess.run(["taskkill", "/IM", f"{name}.exe", "/F"],
                       capture_output=True, text=True)
    # InstanceServer держит порт ещё несколько секунд после /F — без паузы
    # новый ClientG может тихо завершиться при старте
    time.sleep(10)


def game_running() -> bool:
    r = subprocess.run(["tasklist"], capture_output=True, text=True)
    return any(p in r.stdout for p in GAME_PROCESSES)


# --- Проверка состояния экрана по цвету ---------------------------------------

def is_red_dominant(rgb) -> bool:
    r, g, b = rgb
    return r > 100 and g < 70 and b < 70


def sample_points(points):
    """Один скриншот на все точки — быстрее и согласованнее."""
    from PIL import ImageGrab
    make_dpi_aware()
    img = ImageGrab.grab().convert("RGB")
    return {p: img.getpixel(p) for p in points}


def save_debug_shot(name: str, img=None) -> None:
    os.makedirs(DEBUG_DIR, exist_ok=True)
    path = os.path.join(DEBUG_DIR, name + ".png")
    if img is None:
        from PIL import ImageGrab
        make_dpi_aware()
        img = ImageGrab.grab()
    img.save(path)
    print(f"[*] Скриншот для отладки: {path}")


# --- Клик с масштабированием под окно игры ------------------------------------

def scaled_point(rect, ref_xy):
    x, y = rect[0], rect[1]
    w, h = rect[2], rect[3]
    if w <= 0 or h <= 0:
        w, h = REF_W, REF_H
    return (int(x + ref_xy[0] * w / REF_W), int(y + ref_xy[1] * h / REF_H))


def click(rect, ref_xy) -> None:
    import pyautogui
    pyautogui.FAILSAFE = False
    x, y = scaled_point(rect, ref_xy)
    print(f"[*] Клик в ({x}, {y})")
    pyautogui.click(x, y)


def click_launcher_red_alert(rect) -> None:
    """Клик по кнопке Red Alert Remastered в окне лаунчера (координаты из эталонного окна 700x773)."""
    import pyautogui
    pyautogui.FAILSAFE = False
    x = int(rect[0] + 518 * rect[2] / 700)
    y = int(rect[1] + 476 * rect[3] / 773)
    print(f"[*] Клик по Red Alert в лаунчере: ({x}, {y})")
    pyautogui.click(x, y)


def launch_via_launcher() -> bool:
    """Запуск через ClientLauncherG + клик по кнопке Red Alert. Возвращает True, если окно игры появилось."""
    launcher = os.path.join(GAME_DIR, "ClientLauncherG.exe")
    if not os.path.isfile(launcher):
        return False
    subprocess.Popen([launcher], cwd=GAME_DIR)

    deadline = time.time() + 60
    lfound = None
    while time.time() < deadline:
        found = find_game_window("CnCRemastered")
        if found:
            lfound = found
            break
        time.sleep(1)
    if not lfound:
        print("[!] Окно лаунчера не появилось")
        return False

    bring_to_front(lfound[0])
    # Если лаунчер был свёрнут, find_game_window вернул rect-заглушку (0,0,0,0) и
    # клик ушёл бы в (0,0). После развёртывания перезапросим актуальный rect.
    if lfound[1] == (0, 0, 0, 0):
        lfound = find_game_window("CnCRemastered") or lfound
    click_launcher_red_alert(lfound[1])
    return wait_game_window(TIMEOUT_WINDOW)


def launch_direct() -> bool:
    """Резервный способ: прямой запуск ClientG.exe с аргументами лаунчера."""
    subprocess.Popen([os.path.join(GAME_DIR, CLIENT_EXE)] + LAUNCH_ARGS, cwd=GAME_DIR)
    return wait_game_window(TIMEOUT_WINDOW)


def wait_game_window(timeout: int):
    """Ждём окно игры нормального размера; процесс жив, но окна нет = зависание на старте."""
    global GAME_WIN
    user32 = ctypes.windll.user32
    deadline = time.time() + timeout
    while time.time() < deadline:
        found = find_game_window(WINDOW_TITLE_SUBSTR)
        if found:
            hwnd = found[0]
            # Если окно свёрнуто (rect-заглушка 0,0,0,0) - развернуть и перезапросить rect,
            # иначе scaled_point посчитает координаты от нуля и клики уйдут мимо.
            if found[1] == (0, 0, 0, 0):
                restore_window(hwnd)
                found = find_game_window(WINDOW_TITLE_SUBSTR) or found
            GAME_WIN = found
            print(f"[+] Окно игры найдено: hwnd={found[0]}, rect={found[1]}")
            return True
        time.sleep(2)
    print("[!] Окно игры не появилось (зависание на старте?)")
    return False


# --- Основные шаги -------------------------------------------------------------

def wait_menu_ready(hwnd_rect) -> None:
    """Ждём, пока главное меню отрисовано (красные кнопки A и C)."""
    deadline = time.time() + TIMEOUT_MENU
    while time.time() < deadline:
        pts = sample_points([PT_CHECK_MENU_A, PT_CHECK_MENU_C])
        if is_red_dominant(pts[PT_CHECK_MENU_A]) and is_red_dominant(pts[PT_CHECK_MENU_C]):
            print("[+] Главное меню Red Alert готово")
            return
        time.sleep(2)
    save_debug_shot("menu_not_ready")
    raise TimeoutError(f"Главное меню не появилось за {TIMEOUT_MENU} сек")


def wait_lobby_ready() -> None:
    """Ждём лобби схватки: слот игрока красный (D), а центр экрана уже не красная кнопка меню (A)."""
    deadline = time.time() + TIMEOUT_LOBBY
    while time.time() < deadline:
        pts = sample_points([PT_CHECK_MENU_A, PT_CHECK_LOBBY_D])
        if is_red_dominant(pts[PT_CHECK_LOBBY_D]) and not is_red_dominant(pts[PT_CHECK_MENU_A]):
            print("[+] Лобби схватки открыто")
            return
        time.sleep(1)
    save_debug_shot("lobby_not_ready")
    raise TimeoutError(f"Лобби схватки не появилось за {TIMEOUT_LOBBY} сек")


def watch_action_log(timeout: int = 300) -> None:
    """Ждём в aiboost-action.log строку успешного старта инстанса (мод AIBoost)."""
    log_path = os.path.join(GAME_DIR, "aiboost-action.log")
    if not os.path.isfile(log_path):
        print("[!] aiboost-action.log не найден — пропускаю наблюдение за логом")
        return
    start_size = os.path.getsize(log_path)
    deadline = time.time() + timeout
    while time.time() < deadline:
        try:
            with open(log_path, "rb") as f:
                f.seek(start_size)
                tail = f.read().decode("utf-8", errors="replace")
            if "COMPLETED successfully" in tail or "Start_Instance" in tail:
                print("[+] Инстанс сквармиша запущен (лог AIBoost)")
                return
        except OSError:
            pass
        time.sleep(3)
    print("[!] За отведённое время подтверждения старта в логе не появилось")


# --- Точка входа ----------------------------------------------------------------

def main() -> int:
    args = sys.argv[1:]
    restart = "--restart" in args
    watch_log = "--watch-log" in args

    exe_path = os.path.join(GAME_DIR, CLIENT_EXE)
    if not os.path.isfile(exe_path):
        print(f"[ОШИБКА] {exe_path} не найден")
        return 1

    make_dpi_aware()

    if game_running():
        if restart:
            print("[*] Завершаю старые процессы игры...")
            kill_game_processes()
        else:
            print("[!] Игра уже запущена. Используй --restart для перезапуска.")
            return 0

    for attempt in range(1, 4):
        if game_running():
            print("[*] Завершаю процессы предыдущей попытки...")
            kill_game_processes()
        print(f"[*] Попытка {attempt}: запуск через лаунчер + клик по Red Alert")
        if launch_via_launcher():
            break
        print("[!] Лаунчер-путь не сработал — пробую прямой запуск ClientG.exe")
        kill_game_processes()
        if launch_direct():
            break

    if not GAME_WIN:
        print("[ОШИБКА] Окно игры не появилось за отведённое время (3 попытки)")
        return 1
    hwnd, rect = GAME_WIN
    bring_to_front(hwnd)

    try:
        wait_menu_ready(rect)
        click(rect, PT_MENU_SKIRMISH)
        wait_lobby_ready()
        click(rect, PT_LOBBY_START)
    except TimeoutError as e:
        print(f"[ОШИБКА] {e}")
        return 1

    print("[+] Клик «Начать» выполнен — сквармиш запускается (человек против ИИ).")
    if watch_log:
        watch_action_log()
    else:
        print("    (для подтверждения старта инстанса запусти с --watch-log)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
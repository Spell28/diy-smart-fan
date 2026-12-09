"""Перед сборкой вносит три правки в NimBLE-Arduino. Без первой мост падает при отключении телефона.

Хост NimBLE держит массивы по номеру соединения
(slave_conn, g_max_tx_time и др.) размером MAX_CONNECTIONS + 1, а у контроллера
ESP32-S3 просит MAX_CONNECTIONS + 2 слота (ещё реклама и поиск). Номер соединения —
это номер слота, поэтому он бывает и MAX_CONNECTIONS + 1. Тогда slave_conn[N] = 1
пишет за границу массива, прямо в голову списка ble_gap_update_entries, и при
следующем отключении NimBLE падает на адресе 0x15 (LoadProhibited).

Правка 1: массивы на 2 элемента больше — вмещают любой номер слота.
Правка 2: лимит подключений 4 (станок, пульсометр, телефон + запас). Ядро Arduino
задаёт 3 в sdkconfig.h и перебивает флаг -D, поэтому значение ставим в блок
пользовательских настроек nimconfig.h. Больше 4 нельзя: контроллер примет
не больше 6 слотов (CONFIG_BT_CTRL_BLE_MAX_ACT), иначе «Invalid value of ble_max_act».
Правка 3: выключен CONN_REATTEMPT. С ним после сорвавшегося подключения телефона хост сам
включает рекламу, но с пустыми данными: приложения не видят мост до перезагрузки платы.

Файлы лежат в скачанной библиотеке, поэтому правки вносятся перед каждой сборкой;
повторный запуск ничего не меняет. Нет библиотеки или правки не те — сборка
останавливается: прошивка без них соберётся, но будет падать.
"""
from pathlib import Path

Import("env")  # noqa: F821 — даёт PlatformIO

MAX_CONN = 4
src = (Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env.subst("$PIOENV")  # noqa: F821
       / "NimBLE-Arduino" / "src")


def patch(path: Path, *edits: tuple[str, str, int]):
    """Все правки одного файла: (что заменить, на что, сколько раз встречается)."""
    text = path.read_text(encoding="utf-8")
    if all(new in text for _, new, _ in edits):
        return  # уже исправлено
    if "smart_fan" in text:
        # Правки от другой версии скрипта (например, сменили MAX_CONN): новая легла бы
        # рядом со старой, и какая победит — не видно. Начинаем с чистой библиотеки.
        raise SystemExit(f"patch_nimble: в {path.name} старые правки — удалите .pio/libdeps и соберите снова")
    for old, new, count in edits:
        if text.count(old) != count:
            raise SystemExit(f"patch_nimble: в {path.name} ожидал {count}× «{old.strip()}» — проверьте версию NimBLE")
        text = text.replace(old, new)
    path.write_text(text, encoding="utf-8")
    print(f"patch_nimble: {path.name} — исправлено")


def patch_all():
    if not src.exists():
        raise SystemExit(f"patch_nimble: нет {src} — без правок NimBLE мост падает, сборка остановлена")
    host = src / "nimble" / "nimble" / "host" / "src"
    # Правка 1: размеры массивов по номеру соединения.
    patch(host / "ble_gap.c",
          ("MYNEWT_VAL(BLE_MAX_CONNECTIONS) + 1]", "MYNEWT_VAL(BLE_MAX_CONNECTIONS) + 3] /* smart_fan */", 4),
          ("MYNEWT_VAL(BLE_MAX_CONNECTIONS) + 1 ]", "MYNEWT_VAL(BLE_MAX_CONNECTIONS) + 3 ] /* smart_fan */", 1))
    patch(host / "ble_hs_hci_evt.c",
          ("MYNEWT_VAL(BLE_MAX_CONNECTIONS) + 1]", "MYNEWT_VAL(BLE_MAX_CONNECTIONS) + 3] /* smart_fan */", 1))
    # Правки 2 и 3: лимит подключений и повтор рекламы.
    anchor = "// #define CONFIG_BT_NIMBLE_MAX_CONNECTIONS 3\n"
    patch(src / "nimconfig.h",
          (anchor, anchor + "/* smart_fan: лимит подключений */\n#undef CONFIG_BT_NIMBLE_MAX_CONNECTIONS\n"
                            f"#define CONFIG_BT_NIMBLE_MAX_CONNECTIONS {MAX_CONN}\n"
                            "/* smart_fan: без повтора рекламы хостом */\n"
                            "#undef CONFIG_BT_NIMBLE_ENABLE_CONN_REATTEMPT\n", 1))


# При очистке библиотеки может ещё не быть, а старые правки не должны мешать её удалить.
if not env.IsCleanTarget():  # noqa: F821
    patch_all()

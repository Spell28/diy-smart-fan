"""Перед сборкой прошивки собирает пульт из ui/ и кладёт его в заголовок web_ui_pages.h.

Пульт на React собирает npm (нужен Node.js), на выходе один файл ui/dist/index.html.
Он сжимается: плата отдаёт его как есть, распаковывает браузер. update.html — запасная
страница обновления, она простая и в сборке не участвует.

npm запускается, только если файлы пульта изменились, а заголовок переписывается, только
если изменилась страница: иначе каждая сборка пересобирала бы веб-модуль.
"""
import gzip
import hashlib
import re
import shutil
import subprocess
from pathlib import Path

Import("env")  # noqa: F821 — даёт PlatformIO

UI = Path(env.subst("$PROJECT_DIR")) / "ui"  # noqa: F821
PAGE = UI / "dist" / "index.html"
BUILT_FROM = UI / "dist" / "built-from.txt"  # отпечаток исходников, из которых собран dist
INSTALLED_FROM = UI / "node_modules" / ".installed-from.txt"  # то же для зависимостей
OUT_DIR = Path(env.subst("$BUILD_DIR")) / "generated"  # noqa: F821
OUT = OUT_DIR / "web_ui_pages.h"
MIN_NODE = (22, 13)
DELIM = "UI"  # R"UI( … )UI" — такой последовательности в update.html быть не должно


def fingerprint(files: list) -> str:
    digest = hashlib.sha256()
    for file in files:
        digest.update(file.relative_to(UI).as_posix().encode() + b"\0" + file.read_bytes() + b"\0")
    return digest.hexdigest()


def is_current(stamp: Path, expected: str) -> bool:
    return stamp.exists() and stamp.read_text() == expected


def check_node():
    command = shutil.which("node")
    if not command:
        raise SystemExit("embed_ui: не найден Node.js, на нём собирается пульт: https://nodejs.org")
    version = subprocess.run([command, "--version"], capture_output=True, text=True).stdout.strip()
    found = re.match(r"v(\d+)\.(\d+)", version)
    if not found or tuple(map(int, found.groups())) < MIN_NODE:
        raise SystemExit(f"embed_ui: нужен Node.js {MIN_NODE[0]}.{MIN_NODE[1]} или новее, а здесь {version or '?'}: "
                         "https://nodejs.org")


def npm(*args: str):
    command = shutil.which("npm")
    if not command:
        raise SystemExit("embed_ui: не найден npm. Пульт собирается через Node.js: https://nodejs.org")
    if subprocess.run([command, *args], cwd=UI).returncode != 0:
        raise SystemExit(f"embed_ui: не получилось «npm {' '.join(args)}» в папке ui, причина выше")


def build_page():
    lock = [UI / "package.json", UI / "package-lock.json"]
    sources = [*lock, UI / "index.html", UI / "vite.config.ts", UI / "tsconfig.json"]
    sources += sorted(file for file in (UI / "src").rglob("*") if file.suffix in (".ts", ".tsx", ".css"))
    built_from = fingerprint(sources)
    if PAGE.exists() and is_current(BUILT_FROM, built_from):
        return

    check_node()
    installed_from = fingerprint(lock)
    if not is_current(INSTALLED_FROM, installed_from):
        npm("ci", "--no-audit", "--no-fund")
        INSTALLED_FROM.write_text(installed_from)
    npm("run", "build")
    BUILT_FROM.write_text(built_from)


def bytes_constant(name: str, data: bytes) -> str:
    rows = (data[i:i + 32] for i in range(0, len(data), 32))
    body = "\n".join(",".join(map(str, row)) + "," for row in rows)
    return f"constexpr uint8_t {name}[] = {{\n{body}\n}};\n"


def text_constant(name: str, text: str) -> str:
    if f'){DELIM}"' in text:
        raise SystemExit(f'embed_ui: в {name} встретилось «){DELIM}"» — смените DELIM')
    return f'constexpr const char {name}[] = R"{DELIM}({text}){DELIM}";\n'


def embed():
    page = gzip.compress(PAGE.read_bytes(), compresslevel=9, mtime=0)
    header = (
        "// Создан scripts/embed_ui.py из ui/ — не править, правится там.\n"
        "#pragma once\n\n#include <cstdint>\n\nnamespace web {\n\n"
        + bytes_constant("kIndexHtmlGz", page) + "\n"
        + text_constant("kUpdateHtml", (UI / "update.html").read_text(encoding="utf-8"))
        + "\n}  // namespace web\n"
    )
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    if not OUT.exists() or OUT.read_text(encoding="utf-8") != header:
        OUT.write_text(header, encoding="utf-8")
        print(f"embed_ui: страница пульта собрана ({len(page) // 1024} КБ в сжатом виде)")


# Для очистки пульт не нужен.
if not env.IsCleanTarget():  # noqa: F821
    build_page()
    embed()
env.Append(CPPPATH=[str(OUT_DIR)])  # noqa: F821

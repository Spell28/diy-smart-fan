"""Перед сборкой чинит разбор входящих данных в ESPAsyncWebServer 3.12.1.

/ws открыт без пароля, а тело запроса библиотека разбирает раньше, чем проверит пароль.
Без этих правок любая программа в домашней сети роняла бы плату.

AsyncWebSocket.cpp — кадры WebSocket:
  1. Кадр из одного байта: длина остатка уходит ниже нуля, и библиотека читает и портит
     чужую память. Кадр с 64-битной длиной может зациклить разбор. Такие и неполные
     заголовки — закрываем соединение. Обычный браузер их не шлёт.
  2. Короткий кадр закрытия: причина читалась за границей пакета.
  3. Данные после кадра закрытия: к этому времени объект клиента уже может быть удалён.
  4. Поток ping без чтения ответов: очередь ответов росла, пока не кончится память.

WebRequest.cpp — HTTP-запрос:
  5. Пределы: строка заголовка и поле формы — до 1 КБ, все заголовки — до 4 КБ и 32 штук,
     все поля формы — до 2 КБ и 16 штук. Без них POST /update с формой «a&a&a…» или длинным
     текстовым полем копил память, пока она не кончится. Больше предела — соединение
     закрывается. Браузер шлёт около 1 КБ заголовков, пульт — одно поле с файлом.

Файлы лежат в скачанной библиотеке, поэтому правки вносятся перед каждой сборкой; повторный
запуск ничего не меняет. Нет библиотеки или версия другая — сборка останавливается.
"""
from pathlib import Path

Import("env")  # noqa: F821 — даёт PlatformIO

SRC = (Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env.subst("$PIOENV")  # noqa: F821
       / "ESPAsyncWebServer" / "src")

WEBSOCKET_EDITS = (
    ("      const uint8_t *fdata = data;\n",
     """      const uint8_t *fdata = data;
      /* smart_fan 1: заголовок, который нельзя разобрать. close() удаляет этот объект */
      const uint8_t shortLen = plen < 2 ? 127 : fdata[1] & 0x7F;
      if (shortLen == 127 || (shortLen == 126 && plen < 4)) {
        _status = WS_DISCONNECTED;
        AsyncClient *c = _client;
        if (c) {
          c->close();
        }
        return;
      }
"""),
    ("        if (datalen) {\n          uint16_t reasonCode",
     "        if (datalen >= 2) { /* smart_fan 2 */\n          uint16_t reasonCode"),
    ("(uint8_t *)reasonString, strlen(reasonString));",
     "(uint8_t *)reasonString, strnlen(reasonString, datalen - 2) /* smart_fan 2 */);"),
    ("          _queueControl(WS_DISCONNECT, data, datalen);\n        }\n",
     "          _queueControl(WS_DISCONNECT, data, datalen);\n"
     "          return; /* smart_fan 3: _queueControl мог закрыть соединение и удалить этот объект */\n        }\n"),
    ("        _queueControl(WS_PONG, data, datalen);\n",
     "        if (_status != WS_CONNECTED) {\n"
     "          return; /* smart_fan 3: вместе с ответом мог бы уйти и ждущий кадр закрытия */\n        }\n"
     "        _queueControl(WS_PONG, data, datalen);\n"),
    ("  if (!data) {\n    len = 0;\n  } else if (len > 125) {",
     "  if (opcode == WS_PONG && _controlQueue.size() >= 8) {\n"
     "    return false; /* smart_fan 4: ответы не читают — новые не копим */\n  }\n\n"
     "  if (!data) {\n    len = 0;\n  } else if (len > 125) {"),
)

# Отказ: _parseState = PARSE_REQ_FAIL и abort(), как библиотека делает сама при ошибках
# разбора. По этому состоянию _onData прекращает разбор куска, и обработчик не вызывается.
FAIL = "_parseState = PARSE_REQ_FAIL;\n{i}abort();\n{i}return;"


def fail(indent):
    return FAIL.format(i=" " * indent)


REQUEST_EDITS = (
    ("void AsyncWebServerRequest::_onData(void *buf, size_t len) {\n",
     "/* smart_fan 5: пределы разбора запроса — до проверки пароля */\n"
     "static constexpr size_t kSmartFanMaxLine = 1024;  // строка заголовка, поле формы\n"
     "static constexpr size_t kSmartFanMaxHeaders = 32, kSmartFanMaxHeaderBytes = 4096;\n"
     "static constexpr size_t kSmartFanMaxParams = 16, kSmartFanMaxParamBytes = 2048;\n"
     "template <typename List> static size_t smartFanBytes(const List &list) {\n"
     "  size_t bytes = 0;\n"
     "  for (const auto &item : list) {\n"
     "    bytes += item.name().length() + item.value().length();\n"
     "  }\n"
     "  return bytes;\n"
     "}\n\n"
     "void AsyncWebServerRequest::_onData(void *buf, size_t len) {\n"),
    # строка заголовка без конца копилась в _temp
    ("      if (i == len) {  // No new line, just add the buffer in _temp\n",
     "      if (_temp.length() + i > kSmartFanMaxLine) { /* smart_fan 5 */\n"
     f"        {fail(8)}\n      }}\n"
     "      if (i == len) {  // No new line, just add the buffer in _temp\n"),
    # после отказа на поле формы оставшиеся байты куска не разбираем
    ("            _parsePlainPostChar(((uint8_t *)buf)[i]);\n          }\n",
     "            _parsePlainPostChar(((uint8_t *)buf)[i]);\n"
     "            if (_parseState == PARSE_REQ_FAIL) { /* smart_fan 5 */\n"
     "              return;\n            }\n          }\n"),
    ("            _parseMultipartPostByte(((uint8_t *)buf)[i], i == len - 1);\n            _parsedLength++;\n",
     "            _parseMultipartPostByte(((uint8_t *)buf)[i], i == len - 1);\n            _parsedLength++;\n"
     "            if (_parseState == PARSE_REQ_FAIL) { /* smart_fan 5 */\n"
     "              return;\n            }\n"),
    ("    if (name.length()) {\n      _params.emplace_back(name, value);\n",
     "    if (name.length() && _params.size() < kSmartFanMaxParams) { /* smart_fan 5: лишние — мимо */\n"
     "      _params.emplace_back(name, value);\n"),
    # application/x-www-form-urlencoded: длина поля и число полей
    ("  if (data && (char)data != '&') {\n    _temp += (char)data;\n  }\n",
     "  if (data && (char)data != '&') {\n"
     "    if (_temp.length() >= kSmartFanMaxLine) { /* smart_fan 5 */\n"
     f"      {fail(6)}\n    }}\n"
     "    _temp += (char)data;\n  }\n"),
    ("    if (name.length()) {\n      _params.emplace_back(name, urlDecode(value), true);\n",
     "    if (name.length() && (_params.size() >= kSmartFanMaxParams\n"
     "                          || smartFanBytes(_params) + _temp.length() > kSmartFanMaxParamBytes)) { /* smart_fan 5 */\n"
     f"      {fail(6)}\n    }}\n"
     "    if (name.length()) {\n      _params.emplace_back(name, urlDecode(value), true);\n"),
    # multipart: текстовое поле (_itemValue), строка заголовка части, число частей
    ("    else                          \\\n      _itemValue += (char)(b);    \\\n",
     "    else if (_itemValue.length() >= kSmartFanMaxLine) { /* smart_fan 5 */ \\\n"
     "      _multiParseState = PARSE_ERROR; \\\n"
     "      _parseState = PARSE_REQ_FAIL; \\\n"
     "      abort(); \\\n"
     "      return; \\\n"
     "    } else                        \\\n      _itemValue += (char)(b);    \\\n"),
    ("    if ((char)data != '\\r' && (char)data != '\\n') {\n      _temp += (char)data;\n    }\n",
     "    if ((char)data != '\\r' && (char)data != '\\n') {\n"
     "      if (_temp.length() >= kSmartFanMaxLine) { /* smart_fan 5 */\n"
     "        _multiParseState = PARSE_ERROR;\n"
     f"        {fail(8)}\n      }}\n"
     "      _temp += (char)data;\n    }\n"),
    ("      } else {\n        _multiParseState = WAIT_FOR_RETURN1;\n",
     "      } else if (_params.size() >= kSmartFanMaxParams\n"
     "                 || smartFanBytes(_params) > kSmartFanMaxParamBytes) { /* smart_fan 5: часть — поле */\n"
     "        _multiParseState = PARSE_ERROR;\n"
     f"        {fail(8)}\n"
     "      } else {\n        _multiParseState = WAIT_FOR_RETURN1;\n"),
    ("    } else {\n      _parseReqHeader();\n    }\n",
     "    } else if (_headers.size() >= kSmartFanMaxHeaders\n"
     "               || smartFanBytes(_headers) + _temp.length() > kSmartFanMaxHeaderBytes) { /* smart_fan 5 */\n"
     "      _parseState = PARSE_REQ_FAIL;\n      abort();\n"
     "    } else {\n      _parseReqHeader();\n    }\n"),
)

TARGETS = (("AsyncWebSocket.cpp", WEBSOCKET_EDITS), ("WebRequest.cpp", REQUEST_EDITS))


def patch(name, edits):
    target = SRC / name
    if not target.exists():
        raise SystemExit(f"patch_webserver: нет {target} — без правок плату можно уронить из сети, сборка остановлена")
    text = target.read_text(encoding="utf-8")
    if all(new in text for _, new in edits):
        return  # уже исправлено
    if "smart_fan" in text:
        raise SystemExit(f"patch_webserver: в {name} старые правки — удалите .pio/libdeps и соберите снова")
    for old, new in edits:
        if text.count(old) != 1:
            raise SystemExit(f"patch_webserver: в {name} ожидал 1× «{old.strip()}» — проверьте версию ESPAsyncWebServer")
        text = text.replace(old, new)
    target.write_text(text, encoding="utf-8")
    print(f"patch_webserver: {name} — исправлено")


# При очистке библиотеки может ещё не быть.
if not env.IsCleanTarget():  # noqa: F821
    for file_name, file_edits in TARGETS:
        patch(file_name, file_edits)

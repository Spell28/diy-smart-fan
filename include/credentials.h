#pragma once
// Пароли: include/secrets.h (не в репозитории), а если его нет — образец.
// Так свежий клон собирается сразу (и в CI), но с паролем из образца
// пульт работает только на чтение, а обновление по Wi-Fi выключено.

#include <cstring>
#include <string_view>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning \
    "Нет include/secrets.h — собираю с образцом: управление и обновление по Wi-Fi будут выключены. cp include/secrets.example.h include/secrets.h"
#include "secrets.example.h"
#endif

namespace credentials {

// Как в secrets.example.h:
constexpr const char* kExampleAdminPass = "smartfan-admin";
constexpr const char* kExampleApPass = "smartfan-setup";

// Пароль пульта публичный (из образца) или слишком короткий — управлять нельзя. Пустое имя
// тоже: с ним библиотека веб-сервера считает, что пароль не задан, и пускает всех.
constexpr bool adminLocked() {
  return std::string_view(secrets::kAdminPass) == kExampleAdminPass ||
         std::string_view(secrets::kAdminPass).size() < 8 ||
         std::string_view(secrets::kAdminUser).empty();
}

// Пульт уже настоящий, а пароль запасной сети «SmartFan» остался из образца: любой рядом
// вошёл бы в неё и подслушал вход в пульт (см. guard.h). Такую сеть не поднимаем.
// Если и пароль пульта из образца — поднимаем: управление всё равно заперто.
constexpr bool apPassPublic() {
  return std::string_view(secrets::kAdminPass) != kExampleAdminPass &&
         std::string_view(secrets::kApPass) == kExampleApPass;
}

// Пустой пароль сделал бы сеть «SmartFan» открытой, а короче 8 символов Wi-Fi не примет.
constexpr bool apPassShort() { return std::string_view(secrets::kApPass).size() < 8; }

}  // namespace credentials

#pragma once
// Образец паролей Wi-Fi. Скопируйте в secrets.h и впишите свою сеть:
//   cp include/secrets.example.h include/secrets.h
// Без secrets.h прошивка собирается с этими значениями (Wi-Fi не подключится,
// но плата поднимет свою сеть «SmartFan» с паролем ниже).

namespace secrets {
constexpr const char* kWifiSsid = "ИМЯ_СЕТИ";
constexpr const char* kWifiPass = "ПАРОЛЬ";
// Своя сеть «SmartFan», если домашняя недоступна. Короче 8 символов — сеть не поднимется. Поменяйте вместе
// с kAdminPass: с новым паролем пульта и этим паролем из образца сеть не поднимется.
constexpr const char* kApPass = "smartfan-setup";
// Имя пользователя пульта. Лучше своё: плата его нигде не показывает. С пустым
// управление будет заперто.
constexpr const char* kAdminUser = "admin";
// Пароль пульта и обновления прошивки по Wi-Fi. Поменяйте!
constexpr const char* kAdminPass = "smartfan-admin";
}  // namespace secrets
